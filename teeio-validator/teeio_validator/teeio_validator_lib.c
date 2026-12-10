/**
 *  Copyright Notice:
 *  Copyright 2026 Intel. All rights reserved.
 *  License: BSD 3-Clause License.
 **/

#include "teeio_validator.h"

#include "ide_test.h"
#include "command.h"
#include "teeio_spdmlib.h"
#include "teeio_validator_lib.h"

extern bool g_pci_log;
extern bool g_libspdm_log;
extern bool g_doe_log;
extern TEEIO_DEBUG_LEVEL g_debug_level;
extern pci_tdisp_interface_id_t g_tdisp_interface_id;

bool parse_ide_test_init(IDE_TEST_CONFIG *test_config, const char* ide_test_ini);
bool pcap_file_init(const char* filepath, uint32_t transport_layer);
void pcap_file_close();
void teeio_init_test_funcs();
void teeio_clean_test_libs();
bool update_test_config_with_given_top_config_id(IDE_TEST_CONFIG *test_config, int top_id, int config_id, const char* test_case, TEEIO_TEST_CATEGORY test_category);
bool is_valid_test_case(const char* test_case_name, TEEIO_TEST_CATEGORY test_category);
TEEIO_TEST_CATEGORY get_test_category_from_configuration(IDE_TEST_CONFIG* test_config, int config_id);
teeio_status_t teeio_check_test_config(IDE_TEST_CONFIG *test_config, char *message, size_t message_size);
teeio_status_t teeio_run_tests_lib(IDE_TEST_CONFIG *test_config, teeio_failure_info_t *failure_info);
void teeio_reset_globals(void);

// pcap_file_init() appends "_<timestamp>.pcap" to the prefix
#define TEEIO_MAX_PCAP_PREFIX_LENGTH (MAX_FILE_NAME - 32)

static bool m_lib_busy = false;
static char m_pcap_prefix[TEEIO_MAX_PCAP_PREFIX_LENGTH] = {0};

static const char *m_teeio_status_strings[TEEIO_STATUS_MAX] = {
  "Success",
  "Invalid parameter",
  "Configuration parse error",
  "Invalid configuration",
  "No test selected",
  "Device not found",
  "PCI/MMIO access error",
  "DOE error",
  "SPDM error",
  "IDE_KM error",
  "TDISP error",
  "CXL TSP error",
  "Out of memory",
  "Not supported",
  "Setup failed",
  "Test configuration failed",
  "Test assertion failed",
  "Teardown failed",
  "Internal error",
  "Busy"
};

const char *teeio_status_to_string(teeio_status_t status)
{
  if((int)status < 0 || (int)status >= (int)TEEIO_STATUS_MAX) {
    return "Unknown status";
  }

  return m_teeio_status_strings[status];
}

static void init_failure_info(teeio_failure_info_t *info)
{
  memset(info, 0, sizeof(*info));
  info->status = TEEIO_STATUS_SUCCESS;
  info->stage = TEEIO_STAGE_NONE;
  info->test_category = TEEIO_TEST_CATEGORY_MAX;
  info->assertion_id = -1;
}

static teeio_status_t set_prepare_failure(teeio_failure_info_t *info, teeio_status_t status, const char *message)
{
  info->status = status;
  info->stage = TEEIO_STAGE_PREPARE;
  snprintf(info->message, sizeof(info->message), "%s", message);
  return status;
}

// Every library call runs in library mode with the default globals and
// registered test libraries.
static void lib_enter(void)
{
  m_lib_busy = true;
  teeio_debug_set_library_mode(true);
  teeio_reset_globals();
  teeio_clear_recorded_error();
  teeio_init_test_funcs();
}

static void lib_leave(void)
{
  teeio_clean_test_libs();
  teeio_clear_recorded_error();
  teeio_reset_globals();
  m_lib_busy = false;
}

void teeio_set_log_callback(teeio_log_cb_t cb, void *ctx)
{
  teeio_debug_set_library_mode(true);
  teeio_debug_set_log_callback(cb, ctx);
}

teeio_status_t teeio_set_pcap_file(const char *path_prefix)
{
  teeio_debug_set_library_mode(true);

  if(m_lib_busy) {
    return TEEIO_STATUS_BUSY;
  }

  if(path_prefix == NULL) {
    m_pcap_prefix[0] = '\0';
    return TEEIO_STATUS_SUCCESS;
  }

  if(path_prefix[0] == '\0' || strlen(path_prefix) >= sizeof(m_pcap_prefix)) {
    return TEEIO_STATUS_INVALID_PARAMETER;
  }

  snprintf(m_pcap_prefix, sizeof(m_pcap_prefix), "%s", path_prefix);
  return TEEIO_STATUS_SUCCESS;
}

static void free_sw_conns(IDE_SWITCH_INTERNAL_CONNECTION *conn)
{
  IDE_SWITCH_INTERNAL_CONNECTION *next = NULL;

  while(conn != NULL) {
    next = conn->next;
    free(conn);
    conn = next;
  }
}

void teeio_free_config(IDE_TEST_CONFIG *config)
{
  if(config == NULL) {
    return;
  }

  for(int i = 0; i < MAX_TOPOLOGY_NUM; i++) {
    free_sw_conns(config->topologies.topologies[i].sw_conn1);
    free_sw_conns(config->topologies.topologies[i].sw_conn2);
  }

  memset(config, 0, sizeof(*config));
}

teeio_status_t teeio_load_config_from_ini(const char *ini_path, IDE_TEST_CONFIG *config)
{
  teeio_debug_set_library_mode(true);

  if(m_lib_busy) {
    return TEEIO_STATUS_BUSY;
  }

  if(ini_path == NULL || config == NULL || ini_path[0] == '\0') {
    return TEEIO_STATUS_INVALID_PARAMETER;
  }

  lib_enter();

  memset(config, 0, sizeof(*config));
  memset(&g_tdisp_interface_id, 0, sizeof(g_tdisp_interface_id));

  teeio_status_t status = TEEIO_STATUS_SUCCESS;
  if(strlen(ini_path) >= MAX_FILE_NAME) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "ini file name is too long.\n"));
    status = TEEIO_STATUS_INVALID_PARAMETER;
  } else if(!parse_ide_test_init(config, ini_path)) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "Parse %s failed.\n", ini_path));
    status = TEEIO_STATUS_CONFIG_PARSE_ERROR;
  } else if(teeio_get_recorded_assert(NULL, 0)) {
    // the INI parser asserts on invalid values
    status = TEEIO_STATUS_CONFIG_PARSE_ERROR;
  }

  if(status == TEEIO_STATUS_CONFIG_PARSE_ERROR && teeio_get_recorded_error(NULL, 0) == TEEIO_STATUS_OUT_OF_MEMORY) {
    status = TEEIO_STATUS_OUT_OF_MEMORY;
  }

  if(status != TEEIO_STATUS_SUCCESS) {
    teeio_free_config(config);
  }

  lib_leave();

  return status;
}

/**
 * Common part of the validation functions.
 * @category: run only the test suites of this category, or TEEIO_TEST_CATEGORY_MAX for all.
 * @case_name: if not NULL, run this test case on @top_id/@config_id instead of the test suites.
 */
static teeio_status_t lib_validate(const IDE_TEST_CONFIG *config, TEEIO_TEST_CATEGORY category,
                                   int top_id, int config_id, const char *case_name,
                                   teeio_failure_info_t *failure_info)
{
  teeio_failure_info_t info;
  teeio_status_t status = TEEIO_STATUS_SUCCESS;
  IDE_TEST_CONFIG *test_config = NULL;
  char message[MAX_LINE_LENGTH] = {0};
  bool pcap_opened = false;

  init_failure_info(&info);
  teeio_debug_set_library_mode(true);

  if(m_lib_busy) {
    status = set_prepare_failure(&info, TEEIO_STATUS_BUSY, "Another library call is active");
    goto Done;
  }

  if(config == NULL) {
    status = set_prepare_failure(&info, TEEIO_STATUS_INVALID_PARAMETER, "config is NULL");
    goto Done;
  }

  lib_enter();

  // The tests write to the configuration (for example the scanned bus of
  // the ports), so they run on a copy.
  test_config = (IDE_TEST_CONFIG *)malloc(sizeof(IDE_TEST_CONFIG));
  if(test_config == NULL) {
    status = set_prepare_failure(&info, TEEIO_STATUS_OUT_OF_MEMORY, "Failed to allocate the test configuration");
    goto Leave;
  }
  memcpy(test_config, config, sizeof(IDE_TEST_CONFIG));

  g_pci_log = test_config->main_config.pci_log;
  g_libspdm_log = test_config->main_config.libspdm_log;
  g_doe_log = test_config->main_config.doe_log;
  g_debug_level = test_config->main_config.debug_level < TEEIO_DEBUG_NUM ?
                  (TEEIO_DEBUG_LEVEL)test_config->main_config.debug_level : TEEIO_DEBUG_VERBOSE;
  teeio_spdm_set_version(test_config->main_config.spdm_version);

  if(case_name != NULL) {
    if(top_id <= 0 || top_id > MAX_TOPOLOGY_NUM || config_id <= 0 || config_id > MAX_CONFIGURATION_NUM ||
       case_name[0] == '\0' || strlen(case_name) >= MAX_CASE_NAME_LENGTH) {
      status = set_prepare_failure(&info, TEEIO_STATUS_INVALID_PARAMETER, "Invalid top_id, config_id or case_name");
      goto Leave;
    }

    category = get_test_category_from_configuration(test_config, config_id);
    if(category == TEEIO_TEST_CATEGORY_MAX) {
      snprintf(message, sizeof(message), "Configuration_%d is not found", config_id);
      status = set_prepare_failure(&info, TEEIO_STATUS_INVALID_CONFIG, message);
      goto Leave;
    }
    info.test_category = category;
    info.top_id = top_id;
    info.config_id = config_id;
    snprintf(info.case_name, sizeof(info.case_name), "%s", case_name);

    if(!is_valid_test_case(case_name, category)) {
      snprintf(message, sizeof(message), "Invalid test case %s", case_name);
      status = set_prepare_failure(&info, TEEIO_STATUS_INVALID_PARAMETER, message);
      goto Leave;
    }

    // The CLI does not parse [TestSuite_x] when a test case is given.
    memset(&test_config->test_suites, 0, sizeof(test_config->test_suites));
    if(!update_test_config_with_given_top_config_id(test_config, top_id, config_id, case_name, category)) {
      snprintf(message, sizeof(message), "Invalid Topology_%d or Configuration_%d", top_id, config_id);
      status = set_prepare_failure(&info, TEEIO_STATUS_INVALID_CONFIG, message);
      goto Leave;
    }
  } else if(category != TEEIO_TEST_CATEGORY_MAX) {
    for(int i = 0; i < MAX_TEST_SUITE_NUM; i++) {
      IDE_TEST_SUITE *suite = test_config->test_suites.test_suites + i;
      if(suite->test_category != category) {
        suite->enabled = false;
      }
    }
  }

  status = teeio_check_test_config(test_config, message, sizeof(message));
  if(status != TEEIO_STATUS_SUCCESS) {
    set_prepare_failure(&info, status, message);
    goto Leave;
  }

  if(m_pcap_prefix[0] != '\0') {
    if(!pcap_file_init(m_pcap_prefix, SOCKET_TRANSPORT_TYPE_PCI_DOE)) {
      status = set_prepare_failure(&info, TEEIO_STATUS_INVALID_PARAMETER, "Failed to open the pcap file");
      goto Leave;
    }
    pcap_opened = true;
  }

  srand((unsigned int)time(NULL));

  status = teeio_run_tests_lib(test_config, &info);

  if(pcap_opened) {
    pcap_file_close();
  }

Leave:
  if(test_config != NULL) {
    free(test_config);
  }
  lib_leave();

Done:
  info.status = status;
  if(failure_info != NULL) {
    *failure_info = info;
  }

  return status;
}

teeio_status_t teeio_validate(const IDE_TEST_CONFIG *config, teeio_failure_info_t *failure_info)
{
  return lib_validate(config, TEEIO_TEST_CATEGORY_MAX, 0, 0, NULL, failure_info);
}

teeio_status_t teeio_validate_case(const IDE_TEST_CONFIG *config, int top_id, int config_id,
                                   const char *case_name, teeio_failure_info_t *failure_info)
{
  if(case_name == NULL) {
    teeio_failure_info_t info;
    init_failure_info(&info);
    set_prepare_failure(&info, TEEIO_STATUS_INVALID_PARAMETER, "case_name is NULL");
    if(failure_info != NULL) {
      *failure_info = info;
    }
    return TEEIO_STATUS_INVALID_PARAMETER;
  }

  return lib_validate(config, TEEIO_TEST_CATEGORY_MAX, top_id, config_id, case_name, failure_info);
}

teeio_status_t teeio_validate_category(const IDE_TEST_CONFIG *config, TEEIO_TEST_CATEGORY category,
                                       teeio_failure_info_t *failure_info)
{
  if((int)category < 0 || (int)category >= (int)TEEIO_TEST_CATEGORY_MAX) {
    teeio_failure_info_t info;
    init_failure_info(&info);
    set_prepare_failure(&info, TEEIO_STATUS_INVALID_PARAMETER, "Invalid test category");
    if(failure_info != NULL) {
      *failure_info = info;
    }
    return TEEIO_STATUS_INVALID_PARAMETER;
  }

  return lib_validate(config, category, 0, 0, NULL, failure_info);
}

teeio_status_t teeio_validate_ide(const IDE_TEST_CONFIG *config, teeio_failure_info_t *failure_info)
{
  return teeio_validate_category(config, TEEIO_TEST_CATEGORY_PCIE_IDE, failure_info);
}

teeio_status_t teeio_validate_cxl_ide(const IDE_TEST_CONFIG *config, teeio_failure_info_t *failure_info)
{
  return teeio_validate_category(config, TEEIO_TEST_CATEGORY_CXL_IDE, failure_info);
}

teeio_status_t teeio_validate_cxl_tsp(const IDE_TEST_CONFIG *config, teeio_failure_info_t *failure_info)
{
  return teeio_validate_category(config, TEEIO_TEST_CATEGORY_CXL_TSP, failure_info);
}

teeio_status_t teeio_validate_tdisp(const IDE_TEST_CONFIG *config, teeio_failure_info_t *failure_info)
{
  return teeio_validate_category(config, TEEIO_TEST_CATEGORY_TDISP, failure_info);
}

teeio_status_t teeio_validate_spdm(const IDE_TEST_CONFIG *config, teeio_failure_info_t *failure_info)
{
  return teeio_validate_category(config, TEEIO_TEST_CATEGORY_SPDM, failure_info);
}

teeio_status_t teeio_validate_multi_ide(const IDE_TEST_CONFIG *config, teeio_failure_info_t *failure_info)
{
  return teeio_validate_category(config, TEEIO_TEST_CATEGORY_MULTI_IDE, failure_info);
}
