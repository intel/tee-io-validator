/**
 *  Copyright Notice:
 *  Copyright 2026 Intel. All rights reserved.
 *  License: BSD 3-Clause License.
 **/

/**
 * @file teeio_validator_lib.h
 *
 * Public interface of libteeio_validator, the library form of teeio_validator.
 *
 * The header is self-contained: it only needs <stdint.h>, <stdbool.h> and
 * <stddef.h>. It holds the test configuration types (IDE_TEST_CONFIG and the
 * types it is built from), which are the same types that the validator uses
 * internally (ide_test.h includes this header), so a configuration can be
 * loaded from an ide_test.ini file or filled in by the caller.
 *
 * Library behavior:
 * - Every validation function stops at the first error, cleans up
 *   (test case teardown, configuration disable, test group teardown) and
 *   returns a teeio_status_t that tells what failed.
 * - The library prints nothing to stdout/stderr and creates no files.
 *   Log output can be received through teeio_set_log_callback() and DOE
 *   traffic can be captured with teeio_set_pcap_file().
 * - The library is not thread-safe. Only one call can be active at a time.
 */

#ifndef __TEEIO_VALIDATOR_LIB_H__
#define __TEEIO_VALIDATOR_LIB_H__

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Major version of the library API. Incremented on incompatible changes. */
#define TEEIO_LIB_VERSION_MAJOR 1
/** Minor version of the library API. Incremented on compatible additions. */
#define TEEIO_LIB_VERSION_MINOR 0
/** Patch version of the library API. */
#define TEEIO_LIB_VERSION_PATCH 0
/** Library API version as a string. */
#define TEEIO_LIB_VERSION_STRING "1.0.0"

/** Max number of root ports and endpoints in [Ports]. */
#define TEEIO_MAX_SUPPORTED_PORTS_NUM 16
/** Max number of [Switch_x] sections. */
#define TEEIO_MAX_SUPPORTED_SWITCHES_NUM 16
/** Max number of ports in one switch. */
#define TEEIO_MAX_SUPPORTED_SWITCH_PORTS_NUM 16
/** Size of IDE_PORT::port_name, including the terminating NUL. */
#define TEEIO_PORT_NAME_LENGTH 32
/** Size of IDE_SWITCH::name, including the terminating NUL. */
#define TEEIO_SWITCH_NAME_LENGTH 32
/** Size of IDE_PORT::bdf ("ssss:bb:dd.f"), including the terminating NUL. */
#define TEEIO_BDF_LENGTH 13
/** Max number of [Topology_x] sections. */
#define TEEIO_MAX_TOPOLOGY_NUM 16
/** Max number of [Configuration_x] sections. */
#define TEEIO_MAX_CONFIGURATION_NUM 32
/** Max number of [TestSuite_x] sections. */
#define TEEIO_MAX_TEST_SUITE_NUM 32
/** Max number of case ids per test case class in a test suite. */
#define TEEIO_MAX_CASE_ID 32
/** Max number of test case classes in a test suite. */
#define TEEIO_MAX_TEST_CASE_NUM 32
/** Max length of a test case name such as "Query.1", including the NUL. */
#define TEEIO_MAX_CASE_NAME_LENGTH 32
/** Size of the name buffers in teeio_failure_info_t. */
#define TEEIO_MAX_NAME_LENGTH 128
/** Size of the message buffer in teeio_failure_info_t. */
#define TEEIO_MAX_MESSAGE_LENGTH 512
/**
 * Max number of streams in one topology:
 * 1 CXL.cachemem IDE + 8 link IDE + 8 selective IDE streams.
 */
#define TEEIO_MAX_IDE_TEST_STREAM_NUM 17
/** IDE_TEST_MAIN_CONFIG::spdm_version value that negotiates the SPDM version. */
#define TEEIO_SPDM_VERSION_AUTO 0

/**
 * Status codes returned by the library.
 *
 * TEEIO_STATUS_SUCCESS is 0. All other values are errors. The values are
 * stable; new codes are only added before TEEIO_STATUS_MAX.
 */
typedef enum {
  /** All selected tests ran and passed. */
  TEEIO_STATUS_SUCCESS = 0,
  /** A NULL pointer or an out-of-range argument was passed. */
  TEEIO_STATUS_INVALID_PARAMETER = 1,
  /** The INI file cannot be read or has a syntax or value error. */
  TEEIO_STATUS_CONFIG_PARSE_ERROR = 2,
  /**
   * The configuration is inconsistent, for example a test suite refers to a
   * missing or disabled topology/configuration, or an unknown test case.
   */
  TEEIO_STATUS_INVALID_CONFIG = 3,
  /** The configuration selects no test to run. */
  TEEIO_STATUS_NO_TEST_SELECTED = 4,
  /** A port is not present at the expected BDF or has an unexpected type. */
  TEEIO_STATUS_DEVICE_NOT_FOUND = 5,
  /** PCI configuration space, MMIO (KCBAR) or ACPI table access failed. */
  TEEIO_STATUS_PCI_ACCESS_ERROR = 6,
  /** DOE mailbox discovery or transfer failed. */
  TEEIO_STATUS_DOE_ERROR = 7,
  /** SPDM connection or session setup failed. */
  TEEIO_STATUS_SPDM_ERROR = 8,
  /** An IDE_KM (or CXL_IDE_KM) message failed. */
  TEEIO_STATUS_IDE_KM_ERROR = 9,
  /** A TDISP message failed. */
  TEEIO_STATUS_TDISP_ERROR = 10,
  /** A CXL TSP message failed. */
  TEEIO_STATUS_CXL_TSP_ERROR = 11,
  /** A memory allocation failed. */
  TEEIO_STATUS_OUT_OF_MEMORY = 12,
  /**
   * The device or platform does not support the requested configuration,
   * or the requested function is not implemented in the validator.
   */
  TEEIO_STATUS_NOT_SUPPORTED = 13,
  /** A test group or test case setup step failed without a more specific cause. */
  TEEIO_STATUS_SETUP_FAILED = 14,
  /** A test configuration enable, check or disable step failed. */
  TEEIO_STATUS_CONFIG_FAILED = 15,
  /** A test case assertion failed. See teeio_failure_info_t::assertion_id. */
  TEEIO_STATUS_TEST_FAILED = 16,
  /** A test group teardown step failed. */
  TEEIO_STATUS_TEARDOWN_FAILED = 17,
  /** An internal consistency check (TEEIO_ASSERT) failed. */
  TEEIO_STATUS_INTERNAL_ERROR = 18,
  /** A library call is already active (re-entrant call, e.g. from the log callback). */
  TEEIO_STATUS_BUSY = 19,
  /** Number of status codes. Not a valid status. */
  TEEIO_STATUS_MAX
} teeio_status_t;

/** Test categories. A configuration and its test suites belong to one category. */
typedef enum {
  /** PCIe IDE (IDE_KM) tests. */
  TEEIO_TEST_CATEGORY_PCIE_IDE = 0,
  /** CXL.cachemem IDE (CXL_IDE_KM) tests. */
  TEEIO_TEST_CATEGORY_CXL_IDE,
  /** CXL TSP tests. */
  TEEIO_TEST_CATEGORY_CXL_TSP,
  /** TDISP tests. */
  TEEIO_TEST_CATEGORY_TDISP,
  /** SPDM responder conformance tests. */
  TEEIO_TEST_CATEGORY_SPDM,
  /** Tests with several IDE streams in one SPDM session. */
  TEEIO_TEST_CATEGORY_MULTI_IDE,
  /** Number of categories. Also used for "no category". */
  TEEIO_TEST_CATEGORY_MAX
} TEEIO_TEST_CATEGORY;

/** Type of a port in [Ports] or in a switch. */
typedef enum {
  IDE_PORT_TYPE_ROOTPORT = 0,
  IDE_PORT_TYPE_ENDPOINT = 1,
  IDE_PORT_TYPE_SWITCH = 2,
  IDE_PORT_TYPE_NUM
} IDE_PORT_TYPE;

/** How the root port and the device are connected. */
typedef enum {
  IDE_TEST_CONNECT_DIRECT = 0,
  IDE_TEST_CONNECT_SWITCH = 1,
  IDE_TEST_CONNECT_P2P = 2,
  IDE_TEST_CONNECT_NUM
} IDE_TEST_CONNECT_TYPE;

/** Type of a topology, a configuration or a test suite. */
typedef enum {
  IDE_TEST_TOPOLOGY_TYPE_SEL_IDE = 0,
  IDE_TEST_TOPOLOGY_TYPE_LINK_IDE = 1,
  IDE_TEST_TOPOLOGY_TYPE_SEL_LINK_IDE = 2,
  IDE_TEST_TOPOLOGY_TYPE_NUM
} IDE_TEST_TOPOLOGY_TYPE;

/** Type of an entry in the streams list of a topology (multi-IDE). */
typedef enum {
  IDE_TEST_STREAM_TYPE_LINK_IDE = 0,
  IDE_TEST_STREAM_TYPE_SEL_IDE = 1,
  IDE_TEST_STREAM_TYPE_CXL_CM_IDE = 2,
  IDE_TEST_STREAM_TYPE_NUM
} IDE_TEST_STREAM_TYPE;

/** CXL IDE mode of a CXL IDE configuration. */
typedef enum {
  CXL_IDE_MODE_CONTAINMENT = 0,
  CXL_IDE_MODE_SKID,
  CXL_IDE_MODE_MAX
} CXL_IDE_MODE;

/** A root port, endpoint or switch port. */
typedef struct
{
  /** Port id, starting at 1. */
  int id;
  /** true if the port is enabled. */
  bool enabled;
  /** Type of the port. */
  IDE_PORT_TYPE port_type;
  /** Name of the port, for example "rootport_1". */
  char port_name[TEEIO_PORT_NAME_LENGTH];
  /** BDF string. The bus is filled in when the topology is scanned. */
  char bdf[TEEIO_BDF_LENGTH];
  /** PCI segment. Filled in when the topology is scanned. */
  uint16_t segment;
  /** PCI bus. Filled in when the topology is scanned. */
  uint8_t bus;
  /** PCI device number. */
  uint8_t device;
  /** PCI function number. */
  uint8_t function;
  /** IDE_KM port index of the port. */
  uint8_t port_index;
} IDE_PORT;

/** The [Ports] section. */
typedef struct
{
  /** Number of valid entries in ports. */
  int cnt;
  /** The ports. */
  IDE_PORT ports[TEEIO_MAX_SUPPORTED_PORTS_NUM];
} IDE_TEST_PORTS_CONFIG;

/** A [Switch_x] section. */
typedef struct {
  /** Switch id, starting at 1. */
  int id;
  /** true if the switch is enabled. */
  bool enabled;
  /** Name of the switch. */
  char name[TEEIO_SWITCH_NAME_LENGTH];
  /** Number of valid entries in ports. */
  int ports_cnt;
  /** The ports of the switch. */
  IDE_PORT ports[TEEIO_MAX_SUPPORTED_SWITCH_PORTS_NUM];
} IDE_SWITCH;

/** All [Switch_x] sections. */
typedef struct {
  /** Number of valid entries in switches. */
  int cnt;
  /** The switches. */
  IDE_SWITCH switches[TEEIO_MAX_SUPPORTED_SWITCHES_NUM];
} IDE_TEST_SWITCHES_CONFIG;

/** Linked list element for one switch hop (upstream port to downstream port) of a topology path. */
typedef struct _IDE_SWITCH_INTERNAL_CONNECTION IDE_SWITCH_INTERNAL_CONNECTION;
/** See IDE_SWITCH_INTERNAL_CONNECTION. */
struct _IDE_SWITCH_INTERNAL_CONNECTION {
  /** Next hop, or NULL. */
  IDE_SWITCH_INTERNAL_CONNECTION *next;
  /** Id of the switch. */
  int switch_id;
  /** Id of the upstream port in the switch. */
  int ups_port;
  /** Id of the downstream port in the switch. */
  int dps_port;
};

/** The [Main] section. */
typedef struct
{
  /** true to log every PCI configuration space access. */
  bool pci_log;
  /** Log level: 0 error, 1 warn, 2 info, 3 verbose (see teeio_log_level_t). */
  uint32_t debug_level;
  /** true to enable the libspdm debug output. */
  bool libspdm_log;
  /** true to log the DOE mailbox traffic. */
  bool doe_log;
  /** Reserved. Not used by the validator. */
  bool wo_tdisp;
  /**
   * true to capture DOE traffic into a pcap file (CLI only). The library
   * ignores this flag; use teeio_set_pcap_file() instead.
   */
  bool pcap_enable;
  /** Requested SPDM version (major << 4 | minor) or TEEIO_SPDM_VERSION_AUTO. */
  uint8_t spdm_version;
} IDE_TEST_MAIN_CONFIG;

/** One stream in the streams list of a topology (multi-IDE). */
typedef struct {
  /** Type of the stream. */
  IDE_TEST_STREAM_TYPE type;
  /** IDE stream id. */
  uint8_t stream_id;
  /** Traffic class. Link IDE and selective IDE only. */
  uint8_t tc;
  /** Selective IDE only: true if addr_base/addr_limit are used instead of the whole device memory window. */
  bool has_addr_range;
  /** Selective IDE only: memory range base. */
  uint64_t addr_base;
  /** Selective IDE only: memory range limit. */
  uint64_t addr_limit;
} IDE_TEST_STREAM;

/** A [Topology_x] section. */
typedef struct {
  /** Topology id, starting at 1. 0 means unused. */
  int id;
  /** true if the topology is enabled. */
  bool enabled;
  /** Type of the topology. */
  IDE_TEST_TOPOLOGY_TYPE type;
  /** Connection type. */
  IDE_TEST_CONNECT_TYPE connection;
  /** Port id of the root port. */
  int root_port;
  /** Port id of the upper port. */
  int upper_port;
  /** Port id of the lower port (the device). */
  int lower_port;
  /** Switch hops of path1, or NULL. Allocated by teeio_load_config_from_ini(). */
  IDE_SWITCH_INTERNAL_CONNECTION *sw_conn1;
  /** Switch hops of path2, or NULL. Allocated by teeio_load_config_from_ini(). */
  IDE_SWITCH_INTERNAL_CONNECTION *sw_conn2;
  /** PCI segment of the root port. */
  uint16_t segment;
  /** PCI bus of the root port. */
  uint8_t bus;
  /** IDE stream id. */
  uint8_t stream_id;
  /** Number of valid entries in streams. Streams are set up in this order in one SPDM session. */
  int streams_cnt;
  /** The streams (multi-IDE). */
  IDE_TEST_STREAM streams[TEEIO_MAX_IDE_TEST_STREAM_NUM];
} IDE_TEST_TOPOLOGY;

/** All [Topology_x] sections. topologies[i] holds Topology_(i+1). */
typedef struct {
  /** Number of topologies. */
  int cnt;
  /** The topologies. */
  IDE_TEST_TOPOLOGY topologies[TEEIO_MAX_TOPOLOGY_NUM];
} IDE_TEST_TOPOLOGYS;

/** Private data of a CXL IDE configuration. */
typedef struct {
  /** CXL IDE mode. */
  CXL_IDE_MODE ide_mode;
} CXL_IDE_PRIV_CONFIG_DATA;

/** Category-specific private data of a configuration. */
typedef union {
  /** CXL IDE private data. */
  CXL_IDE_PRIV_CONFIG_DATA cxl_ide;
} IDE_TEST_CONFIGURATION_PRIV_DATA;

/** A [Configuration_x] section. */
typedef struct {
  /** Configuration id, starting at 1. 0 means unused. */
  int id;
  /** true if the configuration is enabled. */
  bool enabled;
  /** Type of the configuration. It shall match the type of the topology. */
  IDE_TEST_TOPOLOGY_TYPE type;
  /** Test category of the configuration. */
  TEEIO_TEST_CATEGORY test_category;
  /** Bit map of the category-specific configuration items (bit 0 is "default"). */
  uint32_t bit_map;
  /** Category-specific private data. */
  IDE_TEST_CONFIGURATION_PRIV_DATA priv_data;
} IDE_TEST_CONFIGURATION;

/** All [Configuration_x] sections. configurations[i] holds Configuration_(i+1). */
typedef struct {
  /** Number of configurations. */
  int cnt;
  /** The configurations. */
  IDE_TEST_CONFIGURATION configurations[TEEIO_MAX_CONFIGURATION_NUM];
} IDE_TEST_CONFIGURATIONS;

/** The case ids of one test case class in a test suite, for example Query = 1,2. */
typedef struct {
  /** Number of valid entries in cases_id. */
  uint32_t cases_cnt;
  /** Case ids, starting at 1. */
  uint32_t cases_id[TEEIO_MAX_CASE_ID];
} IDE_TEST_CASE;

/** The test cases of a test suite, indexed by the category-specific case class. */
typedef struct {
  /** Case ids per case class. */
  IDE_TEST_CASE cases[TEEIO_MAX_TEST_CASE_NUM];
} IDE_TEST_CASES;

/** A [TestSuite_x] section. */
typedef struct {
  /** Test suite id, starting at 1. 0 means unused. */
  int id;
  /** true if the test suite is enabled. */
  bool enabled;
  /** Type of the test suite. */
  IDE_TEST_TOPOLOGY_TYPE type;
  /** Id of the topology to test. */
  int topology_id;
  /** Id of the configuration to test. */
  int configuration_id;
  /** Test category. It shall match the category of the configuration. */
  TEEIO_TEST_CATEGORY test_category;
  /** Test cases to run. */
  IDE_TEST_CASES test_cases;
} IDE_TEST_SUITE;

/** All [TestSuite_x] sections. */
typedef struct {
  /** Number of test suites. */
  int cnt;
  /** The test suites. */
  IDE_TEST_SUITE test_suites[TEEIO_MAX_TEST_SUITE_NUM];
} IDE_TEST_SUITES;

/**
 * A complete test configuration, as described by an ide_test.ini file.
 * See doc/ide_test_ini.md. Release it with teeio_free_config().
 */
typedef struct {
  /** [Main] */
  IDE_TEST_MAIN_CONFIG main_config;
  /** [Ports] */
  IDE_TEST_PORTS_CONFIG ports_config;
  /** [Switch_x] */
  IDE_TEST_SWITCHES_CONFIG switches_config;
  /** [Topology_x] */
  IDE_TEST_TOPOLOGYS topologies;
  /** [Configuration_x] */
  IDE_TEST_CONFIGURATIONS configurations;
  /** [TestSuite_x] */
  IDE_TEST_SUITES test_suites;
} IDE_TEST_CONFIG;

/** Step of the test flow in which a failure was detected. */
typedef enum {
  /** No failure. */
  TEEIO_STAGE_NONE = 0,
  /** Argument or configuration check before the tests ran. */
  TEEIO_STAGE_PREPARE,
  /** Test group setup (scan, open ports, DOE, SPDM session, ...). */
  TEEIO_STAGE_GROUP_SETUP,
  /** Test configuration support check. */
  TEEIO_STAGE_CONFIG_SUPPORT,
  /** Test configuration enable. */
  TEEIO_STAGE_CONFIG_ENABLE,
  /** Test case setup. */
  TEEIO_STAGE_CASE_SETUP,
  /** Test case run. */
  TEEIO_STAGE_CASE_RUN,
  /** Test configuration check after the test case ran. */
  TEEIO_STAGE_CONFIG_CHECK,
  /** Test case teardown. */
  TEEIO_STAGE_CASE_TEARDOWN,
  /** Test configuration disable. */
  TEEIO_STAGE_CONFIG_DISABLE,
  /** Test group teardown. */
  TEEIO_STAGE_GROUP_TEARDOWN,
  /** Number of stages. Not a valid stage. */
  TEEIO_STAGE_MAX
} teeio_stage_t;

/**
 * Where the first failure was detected. Filled by the validation functions
 * when the caller passes a non-NULL pointer. Fields that do not apply are
 * set to 0 (ids), -1 (assertion_id), TEEIO_TEST_CATEGORY_MAX or "".
 */
typedef struct {
  /** Same value as returned by the function. */
  teeio_status_t status;
  /** Step of the test flow that failed. */
  teeio_stage_t stage;
  /** Test category of the failing test suite. */
  TEEIO_TEST_CATEGORY test_category;
  /** Id of the failing test suite ([TestSuite_x]). */
  int test_suite_id;
  /** Id of the topology ([Topology_x]). */
  int top_id;
  /** Id of the configuration ([Configuration_x]). */
  int config_id;
  /** Name of the configuration items, for example "default" or "default+pcrc". */
  char config_name[TEEIO_MAX_NAME_LENGTH];
  /** Name of the test case, for example "Query.1". */
  char case_name[TEEIO_MAX_NAME_LENGTH];
  /**
   * Id of the failing assertion as printed in the CLI results
   * ("Assertion<class>.<case>.<assertion_id>"), or -1.
   */
  int assertion_id;
  /** Human-readable detail, for example the assertion text. Never printed by the library. */
  char message[TEEIO_MAX_MESSAGE_LENGTH];
} teeio_failure_info_t;

/** Level of a log message passed to teeio_log_cb_t. */
typedef enum {
  /** Error messages. */
  TEEIO_LOG_LEVEL_ERROR = 0,
  /** Warnings. */
  TEEIO_LOG_LEVEL_WARN = 1,
  /** Information. */
  TEEIO_LOG_LEVEL_INFO = 2,
  /** Verbose debug output. */
  TEEIO_LOG_LEVEL_VERBOSE = 3,
  /** Unconditional output such as the result tables (TEEIO_PRINT). */
  TEEIO_LOG_LEVEL_PRINT = 4,
  /** libspdm debug output. Only produced when IDE_TEST_MAIN_CONFIG::libspdm_log is true. */
  TEEIO_LOG_LEVEL_SPDM = 5
} teeio_log_level_t;

/**
 * Log callback.
 *
 * @param level    Level of the message.
 * @param message  NUL-terminated message, usually ending with '\n'. Only valid during the call.
 * @param ctx      The ctx pointer passed to teeio_set_log_callback().
 *
 * The callback shall not call library functions (they return TEEIO_STATUS_BUSY).
 */
typedef void (*teeio_log_cb_t)(teeio_log_level_t level, const char *message, void *ctx);

/**
 * Get a short description of a status code.
 *
 * @param status  A status code.
 * @return A static NUL-terminated string. Never NULL.
 */
const char *teeio_status_to_string(teeio_status_t status);

/**
 * Set or remove the log callback.
 *
 * Without a callback (the default) all log output is dropped. Messages with a
 * level up to IDE_TEST_MAIN_CONFIG::debug_level, TEEIO_LOG_LEVEL_PRINT
 * messages and, if enabled, TEEIO_LOG_LEVEL_SPDM messages are passed.
 * While a configuration is loaded the level is TEEIO_LOG_LEVEL_WARN.
 *
 * @param cb   Callback, or NULL to drop all output.
 * @param ctx  Opaque pointer passed to cb.
 */
void teeio_set_log_callback(teeio_log_cb_t cb, void *ctx);

/**
 * Enable or disable the pcap capture of DOE traffic.
 *
 * When enabled, every validation call writes the file
 * "<path_prefix>_<YYYY-mm-dd_HH-MM-SS>.pcap". Disabled by default.
 *
 * @param path_prefix  File name prefix, or NULL to disable the capture.
 * @return TEEIO_STATUS_SUCCESS, TEEIO_STATUS_INVALID_PARAMETER if the prefix
 *         is too long, or TEEIO_STATUS_BUSY.
 */
teeio_status_t teeio_set_pcap_file(const char *path_prefix);

/**
 * Load a test configuration from an ide_test.ini file.
 *
 * The configuration is cleared first. All [TestSuite_x] sections are parsed.
 * Release a loaded configuration with teeio_free_config(). On error the
 * configuration is left cleared. Parser messages go to the log callback.
 *
 * @param ini_path  Path of the INI file.
 * @param config    Configuration to fill in.
 * @return TEEIO_STATUS_SUCCESS, TEEIO_STATUS_INVALID_PARAMETER,
 *         TEEIO_STATUS_CONFIG_PARSE_ERROR, TEEIO_STATUS_INTERNAL_ERROR
 *         or TEEIO_STATUS_BUSY.
 */
teeio_status_t teeio_load_config_from_ini(const char *ini_path, IDE_TEST_CONFIG *config);

/**
 * Release the memory that teeio_load_config_from_ini() allocated in a
 * configuration (the switch connection lists) and clear the configuration.
 *
 * @param config  Configuration, or NULL.
 */
void teeio_free_config(IDE_TEST_CONFIG *config);

/**
 * Run all enabled test suites of a configuration.
 *
 * The flow stops at the first failure. Started tests are cleaned up
 * (test case teardown, configuration disable, test group teardown) before
 * the function returns. The configuration is not modified.
 *
 * @param config        Configuration.
 * @param failure_info  Optional. Receives the location of the failure. Cleared on success.
 * @return TEEIO_STATUS_SUCCESS if all tests passed, otherwise the first error.
 */
teeio_status_t teeio_validate(const IDE_TEST_CONFIG *config, teeio_failure_info_t *failure_info);

/**
 * Run one test case on one topology/configuration pair, like the CLI
 * options "-t <top_id> -c <config_id> -s <case_name>". The [TestSuite_x]
 * sections of the configuration are ignored.
 *
 * @param config        Configuration.
 * @param top_id        Topology id (1 .. TEEIO_MAX_TOPOLOGY_NUM).
 * @param config_id     Configuration id (1 .. TEEIO_MAX_CONFIGURATION_NUM).
 * @param case_name     Test case, for example "Query.1" or "Test.IdeStream".
 * @param failure_info  Optional. Receives the location of the failure.
 * @return TEEIO_STATUS_SUCCESS if the test case passed, otherwise the first error.
 */
teeio_status_t teeio_validate_case(const IDE_TEST_CONFIG *config, int top_id, int config_id,
                                   const char *case_name, teeio_failure_info_t *failure_info);

/**
 * Run the enabled test suites of one test category.
 *
 * @param config        Configuration.
 * @param category      Test category.
 * @param failure_info  Optional. Receives the location of the failure.
 * @return TEEIO_STATUS_SUCCESS if all tests passed, TEEIO_STATUS_NO_TEST_SELECTED
 *         if no enabled test suite has this category, otherwise the first error.
 */
teeio_status_t teeio_validate_category(const IDE_TEST_CONFIG *config, TEEIO_TEST_CATEGORY category,
                                       teeio_failure_info_t *failure_info);

/** Run the PCIe IDE test suites. Same as teeio_validate_category(config, TEEIO_TEST_CATEGORY_PCIE_IDE, failure_info). */
teeio_status_t teeio_validate_ide(const IDE_TEST_CONFIG *config, teeio_failure_info_t *failure_info);

/** Run the CXL IDE test suites. Same as teeio_validate_category(config, TEEIO_TEST_CATEGORY_CXL_IDE, failure_info). */
teeio_status_t teeio_validate_cxl_ide(const IDE_TEST_CONFIG *config, teeio_failure_info_t *failure_info);

/** Run the CXL TSP test suites. Same as teeio_validate_category(config, TEEIO_TEST_CATEGORY_CXL_TSP, failure_info). */
teeio_status_t teeio_validate_cxl_tsp(const IDE_TEST_CONFIG *config, teeio_failure_info_t *failure_info);

/** Run the TDISP test suites. Same as teeio_validate_category(config, TEEIO_TEST_CATEGORY_TDISP, failure_info). */
teeio_status_t teeio_validate_tdisp(const IDE_TEST_CONFIG *config, teeio_failure_info_t *failure_info);

/** Run the SPDM test suites. Same as teeio_validate_category(config, TEEIO_TEST_CATEGORY_SPDM, failure_info). */
teeio_status_t teeio_validate_spdm(const IDE_TEST_CONFIG *config, teeio_failure_info_t *failure_info);

/** Run the multi-IDE test suites. Same as teeio_validate_category(config, TEEIO_TEST_CATEGORY_MULTI_IDE, failure_info). */
teeio_status_t teeio_validate_multi_ide(const IDE_TEST_CONFIG *config, teeio_failure_info_t *failure_info);

#ifdef __cplusplus
}
#endif

#endif
