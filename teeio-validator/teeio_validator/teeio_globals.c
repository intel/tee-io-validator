/**
 *  Copyright Notice:
 *  Copyright 2026 Intel. All rights reserved.
 *  License: BSD 3-Clause License.
 **/

#include "teeio_validator.h"

#include "ide_test.h"

// Process-wide state of the validator. It is set by the CLI (cmdline.c) or
// by the library API (teeio_validator_lib.c).
char g_bdf[] = {'2','a',':','0','0','.','0','\0'};
char g_rp_bdf[] = {'2','9',':','0','2','.','0','\0'};
bool g_skip_tdisp = false;
uint8_t g_stream_id = 0;
bool g_pci_log = false;
bool g_ide_key_refresh = false;
TEST_IDE_TYPE g_test_ide_type = TEST_IDE_TYPE_SEL_IDE;
TEEIO_TEST_CATEGORY g_test_category = TEEIO_TEST_CATEGORY_MAX;
int g_top_id = -1;
int g_config_id = -1;
char g_test_case[MAX_CASE_NAME_LENGTH] = {0};
bool g_run_test_suite = true;
bool g_teeio_fixed_key = false;
pci_tdisp_interface_id_t g_tdisp_interface_id = {0};
int g_test_interval = 0;
int g_test_rounds = 0;

TEEIO_DEBUG_LEVEL g_debug_level = TEEIO_DEBUG_WARN;
bool g_libspdm_log = false;
bool g_doe_log = false;
uint16_t g_scan_segment = INVALID_SCAN_SEGMENT;
uint8_t g_scan_bus = INVALID_SCAN_BUS;

FILE* m_logfile = NULL;

/**
 * Restore the initial values of the globals above, except
 * g_tdisp_interface_id which is set when an INI file is parsed and
 * m_logfile which is owned by the CLI.
 */
void teeio_reset_globals(void)
{
  snprintf(g_bdf, sizeof(g_bdf), "2a:00.0");
  snprintf(g_rp_bdf, sizeof(g_rp_bdf), "29:02.0");
  g_skip_tdisp = false;
  g_stream_id = 0;
  g_pci_log = false;
  g_ide_key_refresh = false;
  g_test_ide_type = TEST_IDE_TYPE_SEL_IDE;
  g_test_category = TEEIO_TEST_CATEGORY_MAX;
  g_top_id = -1;
  g_config_id = -1;
  memset(g_test_case, 0, sizeof(g_test_case));
  g_run_test_suite = true;
  g_teeio_fixed_key = false;
  g_test_interval = 0;
  g_test_rounds = 0;

  g_debug_level = TEEIO_DEBUG_WARN;
  g_libspdm_log = false;
  g_doe_log = false;
  g_scan_segment = INVALID_SCAN_SEGMENT;
  g_scan_bus = INVALID_SCAN_BUS;
}
