# TEE-IO Device Validation Library

`libteeio_validator.a` is the library form of `teeio_validator`. A larger
product can link it to run a test configuration and get one status code back,
without console output and without files.

The `teeio_validator` command line tool is a thin layer on top of the same
library. Its options, output, log file, pcap file and exit code are not changed.

- Public header: [teeio-validator/include/teeio_validator_lib.h](../teeio-validator/include/teeio_validator_lib.h)
- Sample consumer: [teeio-validator/samples/lib_sample/lib_sample.c](../teeio-validator/samples/lib_sample/lib_sample.c)

## Build

The library is built with the normal build. See
[TEE-IO Device Validation Utility Build](./teeio_validator_build.md).

```
cd teeio-validator/build
cmake -DARCH=x64 -DTOOLCHAIN=GCC -DTARGET=Release -DCRYPTO=mbedtls ..
make -j
```

Output:

- `build/lib/libteeio_validator.a` - validator core and library API
- `build/lib/lib*.a` - the libraries it depends on (validator libraries, libspdm, spdm-emu requester libraries, crypto)
- `build/bin/lib_sample` - sample consumer

## Link

The library is a static library. It is built with the project flags
(`-flto`, so link with the same compiler and `-flto`). Link it together with
its dependent libraries. The order does not matter inside a linker group.
The list below is for `-DCRYPTO=mbedtls`; it is the same list that CMake uses for
`lib_sample` (see `build/samples/lib_sample/CMakeFiles/lib_sample.dir/link.txt`).

```
gcc -flto -I teeio-validator/include my_product.c -o my_product \
  -Wl,--start-group \
  lib/libteeio_validator.a \
  lib/libcxl_tsp_test_lib.a lib/libcxl_tsp_requester_lib.a lib/libtdisp_test_lib.a \
  lib/libspdm_test_lib.a lib/libspdm_responder_conformance_test_lib.a \
  lib/libmulti_ide_test_lib.a lib/libpcie_ide_test_lib.a lib/libpci_tdisp_requester_lib.a \
  lib/libcxl_ide_test_lib.a lib/libspdmlib.a lib/libmemlib.a lib/libspdm_requester_lib.a \
  lib/libspdm_common_lib.a lib/libmbedx509.a lib/libmbedcrypto.a lib/librnglib.a \
  lib/libcryptlib_mbedtls.a lib/libmalloclib.a lib/libspdm_crypt_lib.a \
  lib/libspdm_crypt_ext_lib.a lib/libspdm_secured_message_lib.a \
  lib/libspdm_transport_pcidoe_lib.a lib/libspdm_device_secret_lib_sample.a \
  lib/libpci_doe_requester_lib.a lib/libpci_ide_km_requester_lib.a lib/libplatform_lib.a \
  lib/libcxl_ide_lib.a lib/libpcie_ide_lib.a lib/libhelperlib.a lib/libdebuglib.a \
  lib/libcxl_ide_km_requester_lib.a \
  -Wl,--end-group
```

Inside the CMake build of this repository, link the `teeio_validator_lib`
target, as `samples/lib_sample/CMakeLists.txt` does.

The header only needs `<stdint.h>`, `<stdbool.h>` and `<stddef.h>`. It has
`extern "C"` guards, so it can be used from C++.

## API

```c
const char *teeio_status_to_string(teeio_status_t status);

void teeio_set_log_callback(teeio_log_cb_t cb, void *ctx);
teeio_status_t teeio_set_pcap_file(const char *path_prefix);

teeio_status_t teeio_load_config_from_ini(const char *ini_path, IDE_TEST_CONFIG *config);
void teeio_free_config(IDE_TEST_CONFIG *config);

teeio_status_t teeio_validate(const IDE_TEST_CONFIG *config, teeio_failure_info_t *failure_info);
teeio_status_t teeio_validate_case(const IDE_TEST_CONFIG *config, int top_id, int config_id,
                                   const char *case_name, teeio_failure_info_t *failure_info);
teeio_status_t teeio_validate_category(const IDE_TEST_CONFIG *config, TEEIO_TEST_CATEGORY category,
                                       teeio_failure_info_t *failure_info);

teeio_status_t teeio_validate_ide(const IDE_TEST_CONFIG *config, teeio_failure_info_t *failure_info);
teeio_status_t teeio_validate_cxl_ide(const IDE_TEST_CONFIG *config, teeio_failure_info_t *failure_info);
teeio_status_t teeio_validate_cxl_tsp(const IDE_TEST_CONFIG *config, teeio_failure_info_t *failure_info);
teeio_status_t teeio_validate_tdisp(const IDE_TEST_CONFIG *config, teeio_failure_info_t *failure_info);
teeio_status_t teeio_validate_spdm(const IDE_TEST_CONFIG *config, teeio_failure_info_t *failure_info);
teeio_status_t teeio_validate_multi_ide(const IDE_TEST_CONFIG *config, teeio_failure_info_t *failure_info);
```

| Function | Description |
| --- | --- |
| `teeio_load_config_from_ini` | Parse an [ide_test.ini](./ide_test_ini.md) file into an `IDE_TEST_CONFIG`. All `[TestSuite_x]` sections are parsed. On error the configuration is left cleared. |
| `teeio_free_config` | Free the switch connection lists that the parser allocated and clear the configuration. Call it for every loaded configuration. |
| `teeio_validate` | Run all enabled test suites (like `teeio_validator -f ide_test.ini`). |
| `teeio_validate_case` | Run one test case on one topology/configuration pair (like `teeio_validator -f ide_test.ini -t <top_id> -c <config_id> -s <case_name>`). The test suites in the configuration are ignored. |
| `teeio_validate_category` | Run the enabled test suites of one category. Returns `TEEIO_STATUS_NO_TEST_SELECTED` if there is none. |
| `teeio_validate_ide`, `..._cxl_ide`, `..._cxl_tsp`, `..._tdisp`, `..._spdm`, `..._multi_ide` | Thin wrappers of `teeio_validate_category` for each category. |
| `teeio_set_log_callback` | Receive the log output. Without a callback all output is dropped. |
| `teeio_set_pcap_file` | Capture the DOE traffic of every validation call in `<path_prefix>_<YYYY-mm-dd_HH-MM-SS>.pcap`. |
| `teeio_status_to_string` | Short description of a status code. |

The validation functions do not modify the configuration. They run on a copy.
The `IDE_TEST_CONFIG` type is the same type that the validator uses
internally; it was moved from `ide_test.h` to the public header, and
`ide_test.h` includes the public header. A product can load the configuration
from an INI file or fill it in by code. The array sizes use `TEEIO_*` macros
(for example `TEEIO_MAX_TOPOLOGY_NUM`); the internal names (`MAX_TOPOLOGY_NUM`)
are aliases of them.

`IDE_TEST_CONFIGURATION::bit_map` and the case class index of
`IDE_TEST_CASES::cases[]` have category-specific meanings (see
[ide_test.ini spec](./ide_test_ini.md)). The library checks the test suites
before it runs them and returns `TEEIO_STATUS_INVALID_CONFIG` for unknown
topologies, configurations, ports or test cases.

## Error codes

The flow stops at the first error. The library then cleans up what it started
(test case teardown, test configuration disable, test group teardown, which
closes the SPDM session and the ports) and returns the error.

| Value | Name | Meaning |
| --- | --- | --- |
| 0 | `TEEIO_STATUS_SUCCESS` | All selected tests ran and passed. |
| 1 | `TEEIO_STATUS_INVALID_PARAMETER` | NULL pointer, out-of-range id, unknown test case name or category. |
| 2 | `TEEIO_STATUS_CONFIG_PARSE_ERROR` | The INI file cannot be read or has an invalid value. |
| 3 | `TEEIO_STATUS_INVALID_CONFIG` | A test suite refers to a missing/disabled topology, configuration, port or test case. |
| 4 | `TEEIO_STATUS_NO_TEST_SELECTED` | The configuration selects no test. |
| 5 | `TEEIO_STATUS_DEVICE_NOT_FOUND` | A port is not present at its BDF, or the device has the wrong type. |
| 6 | `TEEIO_STATUS_PCI_ACCESS_ERROR` | Configuration space, `/dev/mem`/KCBAR mapping or ACPI KEYP table access failed (for example no root permission). |
| 7 | `TEEIO_STATUS_DOE_ERROR` | DOE capability missing, DOE discovery or a DOE transfer failed. |
| 8 | `TEEIO_STATUS_SPDM_ERROR` | SPDM connection, certificate, measurement or session failed. |
| 9 | `TEEIO_STATUS_IDE_KM_ERROR` | An IDE_KM or CXL_IDE_KM request failed. |
| 10 | `TEEIO_STATUS_TDISP_ERROR` | A TDISP request failed. |
| 11 | `TEEIO_STATUS_CXL_TSP_ERROR` | A CXL TSP request failed. |
| 12 | `TEEIO_STATUS_OUT_OF_MEMORY` | A memory allocation failed. |
| 13 | `TEEIO_STATUS_NOT_SUPPORTED` | The device or platform does not support the configuration (for example no IDE capability), or the validator does not implement it. |
| 14 | `TEEIO_STATUS_SETUP_FAILED` | A test group or test case setup failed without a more specific cause. |
| 15 | `TEEIO_STATUS_CONFIG_FAILED` | A test configuration enable, check or disable step failed. |
| 16 | `TEEIO_STATUS_TEST_FAILED` | A test case assertion failed. |
| 17 | `TEEIO_STATUS_TEARDOWN_FAILED` | A test group teardown failed. |
| 18 | `TEEIO_STATUS_INTERNAL_ERROR` | An internal check (`TEEIO_ASSERT`, `LIBSPDM_ASSERT`) failed. |
| 19 | `TEEIO_STATUS_BUSY` | A library call is already active (for example a call from the log callback). |

How a status is chosen: where a failure is detected (opening the configuration
space, a DOE transfer, an SPDM or IDE_KM request, ...), the code records a
specific status. When a step of the test flow fails, the first status recorded
in this step is returned. If nothing was recorded, the generic status of the
step is returned (`SETUP_FAILED`, `CONFIG_FAILED`, `TEARDOWN_FAILED`, ...).
A failed test case assertion always returns `TEEIO_STATUS_TEST_FAILED`.

If `failure_info` is not NULL, it tells where the flow stopped:

| Field | Description |
| --- | --- |
| `status` | Same value as returned. |
| `stage` | Step of the flow (`TEEIO_STAGE_GROUP_SETUP`, `TEEIO_STAGE_CASE_RUN`, ...). |
| `test_category`, `test_suite_id`, `top_id`, `config_id`, `config_name` | Test suite, topology and configuration. |
| `case_name` | Test case, for example `Query.1`. Empty if the failure is not in a test case. |
| `assertion_id` | Failed assertion, as in the CLI result `Assertion<class>.<case>.<assertion_id>`, or -1. |
| `message` | Text such as the assertion message or `Scan device failed: 0000:d9:02.0 is not found`. |

## Silence and log callback

Library functions print nothing to stdout or stderr and create no files:

- All output of `TEEIO_PRINT`, `TEEIO_DEBUG`, the libspdm debug output and the
  assertion handler goes through one output switch in `debuglib`. In library
  mode the switch drops the output, or passes it to the log callback.
- No `teeio_log_*.txt` log file is opened. A pcap file is only written after
  `teeio_set_pcap_file()`. The certificate chain and measurement files that the
  CLI writes after the SPDM connection (`device_cert_chain_*.bin`,
  `device_measurement.bin`) are not written.
- `TEEIO_ASSERT` and `LIBSPDM_ASSERT` do not print, abort or hang in library
  mode. The failure is recorded and returned as `TEEIO_STATUS_INTERNAL_ERROR`
  (or as the more specific status that was recorded before, for example a
  `CONFIG_PARSE_ERROR` for an invalid INI value). Note that the code after the
  assertion still runs.

The log callback gets one formatted message per call, without the timestamp
that the CLI adds:

```c
static void my_log(teeio_log_level_t level, const char *message, void *ctx)
{
  fprintf((FILE *)ctx, "[%d] %s", (int)level, message);
}

teeio_set_log_callback(my_log, stderr);
```

| Level | Messages |
| --- | --- |
| `TEEIO_LOG_LEVEL_ERROR` .. `TEEIO_LOG_LEVEL_VERBOSE` | `TEEIO_DEBUG` messages up to `[Main] debug_level` of the configuration (`warn` while a configuration is loaded). |
| `TEEIO_LOG_LEVEL_PRINT` | `TEEIO_PRINT` messages, for example the detailed and summary result tables. |
| `TEEIO_LOG_LEVEL_SPDM` | libspdm debug output, if `[Main] libspdm_log` is set. |

`[Main] pci_log` and `doe_log` add messages to the log callback as in the CLI.

## Example

```c
#include <stdio.h>
#include <stdlib.h>
#include "teeio_validator_lib.h"

int validate_device(const char *ini_path)
{
  IDE_TEST_CONFIG *config = calloc(1, sizeof(*config));
  teeio_failure_info_t failure;
  teeio_status_t status;

  if (config == NULL) {
    return TEEIO_STATUS_OUT_OF_MEMORY;
  }

  status = teeio_load_config_from_ini(ini_path, config);
  if (status == TEEIO_STATUS_SUCCESS) {
    status = teeio_validate_ide(config, &failure);
    if (status != TEEIO_STATUS_SUCCESS) {
      fprintf(stderr, "IDE validation failed: %s (stage %d, case '%s'): %s\n",
              teeio_status_to_string(status), (int)failure.stage,
              failure.case_name, failure.message);
    }
  }

  teeio_free_config(config);
  free(config);
  return (int)status;
}
```

`IDE_TEST_CONFIG` is about 160 KB. Allocate it on the heap.

The sample `lib_sample` shows the full flow:

```
lib_sample [-q] [-v] [-n <rounds>] [-g <category>] [-t <top_id> -c <config_id> -s <case>] <ide_test.ini>
```

`-q` prints nothing (the status is the exit code), `-v` prints the log callback
output to stderr and `-n` calls the API several times in one process.

## Initialization and state

There is no init or deinit function. Each call registers the test libraries,
resets the process-wide validator state (debug level, log flags, CLI-only
options such as `-k`, `-n`, `-e`, `-b`, `-g`) and releases the test libraries
again before it returns, so the library can be called many times in one
process. Each validation call also calls `srand(time(NULL))` as the CLI does.

## Limitations

- The library is not thread-safe and not re-entrant. Only one call can be
  active in a process (a nested call returns `TEEIO_STATUS_BUSY`).
- Testing needs the same privileges as the CLI (root access to the PCI
  configuration space, `/dev/mem` and the ACPI KEYP table).
- A test case runs to its end even after its first failed assertion; the flow
  stops after the test case (then teardown and disable run).
- When a test configuration is not supported by the device, the library
  returns `TEEIO_STATUS_NOT_SUPPORTED`. The CLI only skips such a test.
- CLI-only options are not available in the library: fixed IDE keys (`-k`),
  test rounds and interval (`-n`, `-e`) and the bus/segment override
  (`-b`, `-g`).
- `[Topology_x] tdisp_function_id` is stored in process-wide state, not in
  `IDE_TEST_CONFIG`. The value of the last loaded INI file is used.
- When a `TEEIO_ASSERT` fails, the code after it still runs. Most assertions
  guard internal consistency or failed memory allocations, which the library
  cannot recover from.
- Only the PCIe IDE test group setup releases its partly opened resources
  (ports, KCBAR mapping, SPDM context) when it fails. The setup of the other
  categories behaves as in the CLI and can leave file descriptors or memory
  allocated on a failed setup.
- A few messages inside the spdm-emu/libspdm submodule are printed with
  `printf` and are not controlled by the library (for example in
  `os_stub/rnglib/rng_linux.c` when `/dev/urandom` cannot be read).
