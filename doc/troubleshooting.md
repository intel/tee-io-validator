# TEE-IO Device Validation Utility Troubleshooting

This document lists problems that users of TEE-IO Device Validation Utility often see, with their possible causes and solutions. Each entry starts with the log line that the tool prints. The messages are copied from the source code: `%d`, `%x`, `%s` and similar placeholders are replaced with real values at runtime.

For general questions refer to the [FAQ](./faq.md). If your problem is not listed here, see [Still stuck?](#still-stuck).

## Problems List
- [General debugging tips](#general-debugging-tips)

- [Build problems](#build-problems)
  - [CMake stops with Unkown ARCH, TOOLCHAIN, build type or CRYPTO](#cmake-stops-with-unkown-arch-toolchain-build-type-or-crypto)
  - [CMake cannot find the spdm-emu directories](#cmake-cannot-find-the-spdm-emu-directories)

- [Environment and device discovery problems](#environment-and-device-discovery-problems)
  - [The tool stops responding after a TEEIO_ASSERT line](#the-tool-stops-responding-after-a-teeio_assert-line)
  - [Log, pcap or certificate files cannot be created](#log-pcap-or-certificate-files-cannot-be-created)
  - [Configuration space of a port cannot be opened](#configuration-space-of-a-port-cannot-be-opened)
  - [/dev/mem cannot be opened or KCBAR cannot be mapped](#devmem-cannot-be-opened-or-kcbar-cannot-be-mapped)
  - [KEYP ACPI table is missing or does not list the root port](#keyp-acpi-table-is-missing-or-does-not-list-the-root-port)
  - [Device scan fails](#device-scan-fails)
  - [IDE Extended Capability is not found](#ide-extended-capability-is-not-found)

- [ide_test.ini and command line problems](#ide_testini-and-command-line-problems)
  - [The ini file is missing or cannot be opened](#the-ini-file-is-missing-or-cannot-be-opened)
  - [Invalid command line parameter](#invalid-command-line-parameter)
  - [Failed to parse topology](#failed-to-parse-topology)
  - [Failed to parse configuration](#failed-to-parse-configuration)
  - [TestSuite_x section is missing or incorrect](#testsuite_x-section-is-missing-or-incorrect)
  - [Invalid dev/func in the Ports or Switch_x section](#invalid-devfunc-in-the-ports-or-switch_x-section)
  - [Invalid spdm_version](#invalid-spdm_version)
  - [Not implemented: peer2peer or selective_and_link_ide in pcie-ide tests](#not-implemented-peer2peer-or-selective_and_link_ide-in-pcie-ide-tests)

- [DOE and SPDM problems](#doe-and-spdm-problems)
  - [PCI DOE Extended Capability or SPDM data object is not found](#pci-doe-extended-capability-or-spdm-data-object-is-not-found)
  - [DOE Error bit is set or the device does not respond](#doe-error-bit-is-set-or-the-device-does-not-respond)
  - [SPDM connection fails](#spdm-connection-fails)
  - [Device certificate chain is rejected](#device-certificate-chain-is-rejected)
  - [Requested SPDM version is rejected](#requested-spdm-version-is-rejected)

- [PCIe IDE problems](#pcie-ide-problems)
  - [IDE_KM QUERY does not find the port_index of the device](#ide_km-query-does-not-find-the-port_index-of-the-device)
  - [stream_id is already used](#stream_id-is-already-used)
  - [No free IDE Stream Register Block, KCBar stream or key/iv slot](#no-free-ide-stream-register-block-kcbar-stream-or-keyiv-slot)
  - [KEY_PROG fails](#key_prog-fails)
  - [IDE stream does not reach the Secure state](#ide-stream-does-not-reach-the-secure-state)
  - [Traffic fails although the IDE stream is Secure](#traffic-fails-although-the-ide-stream-is-secure)
  - [The test waits for a key press](#the-test-waits-for-a-key-press)
  - [flit_mode_disable configuration is not supported](#flit_mode_disable-configuration-is-not-supported)
  - [The link does not come back with flit_mode_disable](#the-link-does-not-come-back-with-flit_mode_disable)

- [TDISP problems](#tdisp-problems)
  - [TDISP requests fail in test case setup](#tdisp-requests-fail-in-test-case-setup)

- [CXL-IDE problems](#cxl-ide-problems)
  - [CXL DVSEC or CXL IDE Capability is not found](#cxl-dvsec-or-cxl-ide-capability-is-not-found)
  - [Check and enable IDE mode failed](#check-and-enable-ide-mode-failed)
  - [CXL GET_KEY is not supported](#cxl-get_key-is-not-supported)
  - [CXL IDE Status is not Secure after setup or key refresh](#cxl-ide-status-is-not-secure-after-setup-or-key-refresh)
  - [ide_stop configuration stops with Not implemented](#ide_stop-configuration-stops-with-not-implemented)

- [CXL-TSP problems](#cxl-tsp-problems)
  - [CXL-TSP test group setup fails](#cxl-tsp-test-group-setup-fails)
  - [CXL-TSP cases fail after LockConfiguration](#cxl-tsp-cases-fail-after-lockconfiguration)

- [MULTI-IDE problems](#multi-ide-problems)
  - [Invalid streams entry in Topology_x](#invalid-streams-entry-in-topology_x)
  - [Not enough free IDE resources](#not-enough-free-ide-resources)
  - [addr of a selective_ide stream is outside the device memory window](#addr-of-a-selective_ide-stream-is-outside-the-device-memory-window)

- [Still stuck?](#still-stuck)

## General debugging tips

1. Raise the debug level. Set `debug_level=info` (or `verbose`) in the `[Main]` section of the ini file, or use `-l info` on the command line. The command line option overrides the ini file. An unknown value silently falls back to `warn`. Many failure reasons, for example why a test group setup failed, are printed only at `info` level. Refer to [How to set debug level?](./faq.md#how-to-set-debug-level).
2. Enable the protocol logs. Set `libspdm_log=1` for libspdm messages and `doe_log=1` for DOE mailbox traffic. Refer to [How to enable spdm log?](./faq.md#how-to-enable-spdm-log) and [How to enable doe log?](./faq.md#how-to-enable-doe-log). `pcap_enable=1` writes the DOE traffic to `teeio_pcap_<timestamp>.pcap` in the current directory. For a ready-to-use `[Main]` section, refer to [What is the recommended setup for debugging?](./faq.md#what-is-the-recommended-setup-for-debugging).
3. Find the log. The tool writes everything it prints to `teeio_log_<timestamp>.txt` in the current directory. Refer to [Where to check the ouput log?](./faq.md#where-to-check-the-ouput-log).
4. Read the test result. A failure in a test group setup is shown as `TestGroup (<name>) - setup fail <reason>` in the detailed results. Refer to [How I know if the test is pass or fail?](./faq.md#how-i-know-if-the-test-is-pass-or-fail).
5. Check the IDE registers. `lside -f <ini> -t <top_id>` lists the IDE registers of the ports in a topology. `setide -f <ini> -t <top_id> -c` clears them. Both tools are built together with `teeio_validator` (see [Build binaries](./teeio_validator_build.md#build-binaries)).
6. Go through the checklist in [What I should do if I find test fail?](./faq.md#what-i-should-do-if-i-find-test-fail).
7. Collect this information for an issue report:
   - the full command line (it is the second line of the log, after the tool version),
   - the `ide_test.ini` file,
   - the full `teeio_log_<timestamp>.txt` with `debug_level=verbose`, `libspdm_log=1` and `doe_log=1`,
   - the output of `lspci -vvv` (as root) and `lspci -t`,
   - the output of `lside` for the failing topology,
   - the kernel version (`uname -r`),
   - the platform, BIOS version and BIOS settings,
   - the `.pcap` file if `pcap_enable=1` was set.

## Build problems

### CMake stops with Unkown ARCH, TOOLCHAIN, build type or CRYPTO
**Symptom:**
```
CMake Error at CMakeLists.txt:51 (MESSAGE):
  Unkown ARCH
```
Similar errors: `Unkown TOOLCHAIN`, `Unkown build type`, `Unkown CRYPTO`, `enabling binary build not supported for non-openssl`, `enabling binary build requires path to libcrypto.`, `enabling binary build requires path to libssl.`

**Possible causes:**
- `cmake` was run without the `-DARCH`, `-DTOOLCHAIN`, `-DTARGET` or `-DCRYPTO` option, or with a value that is not supported.
- `ENABLE_BINARY_BUILD=1` was set without `CRYPTO=openssl`, `COMPILED_LIBCRYPTO_PATH` or `COMPILED_LIBSSL_PATH`.

**Solutions:**
1. Use the supported values: `ARCH` = `x64` or `ia32`, `TOOLCHAIN` = `GCC` or `CLANG`, `TARGET` = `Debug` or `Release`, `CRYPTO` = `mbedtls` or `openssl`.
2. Start from a clean build directory with a documented command, for example:
   ```
   cmake -DARCH=x64 -DTOOLCHAIN=GCC -DTARGET=Debug -DCRYPTO=mbedtls ..
   ```

**See also:** [Build binaries](./teeio_validator_build.md#build-binaries), [Example CMake commands](./teeio_validator_build.md#example-cmake-commands)

### CMake cannot find the spdm-emu directories
**Symptom:**
```
CMake Error at CMakeLists.txt:241 (ADD_SUBDIRECTORY):
  ADD_SUBDIRECTORY given source
  ".../teeio-validator/../spdm-emu/libspdm/os_stub/cryptlib_mbedtls"
  which is not an existing directory.
```

**Possible causes:**
- The `spdm-emu` submodule (and its nested `libspdm` submodules) is not initialized. `teeio-validator/CMakeLists.txt` takes libspdm from `../spdm-emu/libspdm`.

**Solutions:**
1. Initialize all submodules from the repository root:
   ```
   git submodule update --init --recursive
   ```
2. Remove the build directory and run `cmake` again.

**See also:** [Build binaries](./teeio_validator_build.md#build-binaries), [Setup build environment](./teeio_validator_build.md#setup-build-environment)

## Environment and device discovery problems

### The tool stops responding after a TEEIO_ASSERT line
**Symptom:** the tool prints a line in this format (file name, line number and the failed expression), then hangs and uses 100% of one CPU:
```
TEEIO_ASSERT: %s(%d): %s
```

**Possible causes:**
- A failed `TEEIO_ASSERT` does not exit. By default it loops forever (`IDE_ASSERT_CONFIG` is `TEEIO_ASSERT_DEADLOOP` in `teeio-validator/library/debuglib/teeio_debug.c`).
- The error lines just before the assertion show the real cause. Common ones are:
  - `Invalid %s df. %s` – see [Invalid dev/func in the Ports or Switch_x section](#invalid-devfunc-in-the-ports-or-switch_x-section).
  - `endpoint(%s) HEADER_TYPE is not 0. (%x)` or an `open ... error!` line for the endpoint – see [Device scan fails](#device-scan-fails).
  - `Failed to open /dev/mem` or `Failed to mmap kcbar` – see [/dev/mem cannot be opened or KCBAR cannot be mapped](#devmem-cannot-be-opened-or-kcbar-cannot-be-mapped).
  - `Not implemented - %s` – see [Not implemented: peer2peer or selective_and_link_ide in pcie-ide tests](#not-implemented-peer2peer-or-selective_and_link_ide-in-pcie-ide-tests) and [ide_stop configuration stops with Not implemented](#ide_stop-configuration-stops-with-not-implemented).
  - In TDISP tests the SPDM setup is checked with `TEEIO_ASSERT`, so an SPDM failure stops the tool here. In CXL-TSP tests only a failure of the SPDM initialization (`spdm_client_init`) does this. See [SPDM connection fails](#spdm-connection-fails).

**Solutions:**
1. Stop the tool with `Ctrl+C`.
2. Find the first `ERROR` line before the `TEEIO_ASSERT` line in `teeio_log_<timestamp>.txt` and fix that problem.
3. If the tool had already programmed IDE registers, clear them before the next run: `setide -f <ini> -t <top_id> -c`.

**See also:** [General debugging tips](#general-debugging-tips)

### Log, pcap or certificate files cannot be created
**Symptom:**
```
Failed to initialize log file [%s]
Failed to init log file!
```
or, with `pcap_enable=1`:
```
Failed to open pcap file [%s]
Failed to open pcap file!
```
or, while saving the device certificates and measurements:
```
Unable to open file %s
```

**Possible causes:**
- The tool writes `teeio_log_<timestamp>.txt`, `teeio_pcap_<timestamp>.pcap`, `device_cert_chain_<slot>.bin` and `device_measurement.bin` to the current working directory. The directory is not writable, or the disk is full.

**Solutions:**
1. Run the tool from a writable directory, for example `cd /root/teeio && /path/to/teeio_validator -f ide_test.ini`.

**See also:** [Where to check the ouput log?](./faq.md#where-to-check-the-ouput-log)

### Configuration space of a port cannot be opened
**Symptom:**
```
open %s error!
```
The path in the message is `/sys/bus/pci/devices/<segment:bus:dev.func>/config`.

**Possible causes:**
- The tool does not run as root. It opens the configuration space with read/write access.
- The BDF does not exist: the `bus`/`segment` in `[Topology_x]` or the dev/func in `[Ports]`/`[Switch_x]` is wrong, or the device is not enumerated.

**Solutions:**
1. Run the tool as root, for example with `sudo`.
2. Compare the BDF in the message with `lspci -D` and `lspci -PP -s <device BDF>`. `bus` in `[Topology_x]` is the bus of the **root port**. `rootport_x` and `endpoint_x` in `[Ports]` hold only dev/func.
3. `-b <bus>` and `-g <segment>` on the command line override `bus` and `segment` of all topologies. Remove them if they are not needed.

**See also:** [Check how TEEIO Device is connected](./teeio_validator_usage.md#check-how-teeio-device-is-connected), [How to enable support for segment different than 0?](./faq.md#how-to-enable-support-for-segment-different-than-0)

### /dev/mem cannot be opened or KCBAR cannot be mapped
**Symptom:**
```
Failed to open /dev/mem
Failed to mmap kcbar
Failed to mmap CXL.cachemem component reg block
```
If the KCBAR cannot be mapped (`Failed to open /dev/mem` or `Failed to mmap kcbar` while the KEYP table is parsed), a `TEEIO_ASSERT` line follows and the tool stops responding. If the CXL.cachemem component registers cannot be mapped, the test group setup fails.

**Possible causes:**
- The tool does not run as root. The root port KCBAR (from the KEYP table) and the CXL.cachemem component registers are mapped through `/dev/mem`.
- Builds before commit `231e096` passed an unaligned KCBAR address to `mmap()`, so `Failed to mmap kcbar` was printed also when running as root.
- *General Linux behavior, not specific to this tool:* the kernel restricts `/dev/mem`, for example in kernel lockdown mode (often active with UEFI Secure Boot) or with `CONFIG_IO_STRICT_DEVMEM`. Check `dmesg` after the failure.

**Solutions:**
1. Run the tool as root.
2. Update to the latest `main` and rebuild.
3. If the kernel blocks `/dev/mem`, use a kernel and boot configuration that allows root access to `/dev/mem` on the test system.

**See also:** [The tool stops responding after a TEEIO_ASSERT line](#the-tool-stops-responding-after-a-teeio_assert-line)

### KEYP ACPI table is missing or does not list the root port
**Symptom:**
```
Error opening KEYP. (%s)
Invalid KEYP signature.
Invalid Checksum.
parse_keyp_table failed.
```
Only `parse_keyp_table failed.` is printed if the table is valid but has no entry for the root port.

**Possible causes:**
- The tool reads `/sys/firmware/acpi/tables/KEYP`. The file is readable only by root.
- The platform BIOS does not publish the KEYP table (Intel Root Complex IDE Key Configuration Unit). The platform does not support it, or the feature is not enabled in the BIOS.
- The KEYP table has no Key Configuration Unit for the protocol of the test (PCIe/CXL.io for PCIe IDE, TDISP and SPDM tests; CXL.cachemem for CXL-IDE tests) that lists the root port at `segment`/`bus`/`rootport_x` of the topology.
- The table is corrupted (wrong signature or checksum).

**Solutions:**
1. Run the tool as root and check that the table exists: `sudo ls -l /sys/firmware/acpi/tables/KEYP`.
2. If the table is missing, check the BIOS version and the BIOS settings for TEE-IO / Root Complex IDE support with your platform vendor.
3. Make sure that `rootport_x`, `bus` and `segment` describe an Intel Root Port with IDE support, not a switch port or a third-party bridge.

**See also:** [Intel Root Complex IDE Key Configuration Unit - Software Programming Guide](https://cdrdv2.intel.com/v1/dl/getContent/732838)

### Device scan fails
**Symptom:** the test group setup shows `Scan device failed.` and the log contains one of:
```
rootport/switch_internal_port(%s) HEADER_TYPE is not 1. (%x)
rootport/switch_internal_port(%s) PrimaryBusNumber is not correct. (%02x, %02x)
```
or the log contains the line below (or an `open ... error!` line for the endpoint), then a `TEEIO_ASSERT` line, and the tool stops responding before it shows a result:
```
endpoint(%s) HEADER_TYPE is not 0. (%x)
```

**Possible causes:**
- `bus` in `[Topology_x]` is not the bus of the root port, so the Primary Bus Number of the port does not match.
- `rootport_x` points to a function that is not a PCI-PCI bridge (Type 1 header), for example the endpoint, or `rootport_x` and `endpoint_x` are swapped.
- `endpoint_x` points to a function that is not a Type 0 function, or the endpoint is not on the secondary bus of the root port (or of the last switch port).
- For `connection = switch`, the `[Switch_x]` ports or the switch part of `path1` are wrong.

**Solutions:**
1. Run `lspci -PP -s <device BDF>`. The first BDF is the root port (host): use its bus as `bus` and its dev/func as `rootport_x`. Use the dev/func of the device as `endpoint_x`.
2. Use `lspci -t` to check the switch ports and the bus numbers behind them.

**See also:** [Check how TEEIO Device is connected](./teeio_validator_usage.md#check-how-teeio-device-is-connected), [PCIE-IDE Section settings](./ide_test_ini.md#pcie-ide-section-settings)

### IDE Extended Capability is not found
**Symptom:** the test group setup shows `Initialize device port failed.` or `Initialize root port failed.` and the log contains:
```
ECAP Offset of IDE is NOT found
```

**Possible causes:**
- The device or the root port does not expose the PCIe IDE Extended Capability.
- The IDE capability is not enabled in the BIOS or in the device firmware.
- `rootport_x` or `endpoint_x` points to another function of the device.

**Solutions:**
1. Check the capability list with `sudo lspci -vvv -s <BDF>`.
2. Enable IDE in the BIOS and the device firmware, or use a device and root port that support IDE.

**See also:** [Device scan fails](#device-scan-fails)

## ide_test.ini and command line problems

### The ini file is missing or cannot be opened
**Symptom:**
```
Invalid -f parameter. %s
-f parameter is missing.
Error opening ide_test_ini file. (%s)
Parse %s failed.
```

**Possible causes:**
- `-f` is not given. It is mandatory.
- The file does not exist at the given path, the path is too long, or it cannot be read.

**Solutions:**
1. Give the ini file with `-f`, for example `./teeio_validator -f pcie_ide.ini`.
2. Use one of the [sample ini files](./sample_ini/) as a starting point.

**See also:** [Usage](./teeio_validator_usage.md#usage), [ide_test.ini spec](./ide_test_ini.md)

### Invalid command line parameter
**Symptom:**
```
Invalid -t parameter. %s
Invalid -c parameter. %s
Invalid -g parameter. %s
Invalid -b parameter. %s
Invalid -n parameter %s
Invalid -e parameter %s
Invalid -t or -c parameter.
Invalid -s parameter.
Invalid -c parameter. %d
Invalid -s parameter. %s
Invalid top_id(%d) or config_id(%d)
```

**Possible causes:**
- `-t` is not in [1, 16] or `-c` is not in [1, 32].
- `-b` or `-g` is not a hexadecimal value with the `0x` prefix (for example `-b 1a` instead of `-b 0x1a`).
- `-n` or `-e` is not a positive number.
- `-s` is given without `-t` and `-c`. In Tester designate mode all three are required.
- `[Configuration_<c>]` or `[Topology_<t>]` does not exist or was not parsed (see [Failed to parse topology](#failed-to-parse-topology)).
- The test case in `-s` does not exist in the category of `[Configuration_<c>]`. The format is `<Class>.<Name>`, for example `Test.IdeStream`, `Test.KeyRefresh` or `Query.1`.

**Solutions:**
1. Check the options with `teeio_validator -h`.
2. Use a test case name of the category of the configuration. Names are case-sensitive. For `pcie-ide` the classes are `Query`, `KeyProg`, `KSetGo`, `KSetStop`, `SpdmSession` and `Test`, for example `KeyProg.2`. The case numbers are in the test case documents linked from the [ide_test.ini spec](./ide_test_ini.md#descriptions-of-sections). `Test.IdeStream` and `Test.KeyRefresh` are available for PCIe IDE and CXL-IDE.

**See also:** [Usage](./teeio_validator_usage.md#usage)

### Failed to parse topology
**Symptom:**
```
Failed to parse topology.
```
or, later, `[%s] topology_%d is not valid.` In the log one of these lines comes first:
```
[%s] type is missing.
[%s] Invalid type. %s
[%s] connection is missing.
[%s] Invalid connection. %s
[%s] bus is missing.
[%s] bus(%x) shall be in [0, 0xff].
[%s] segment(%x) shall be in [0, 0xffff].
[%s] stream_id is missing.
[%s] stream_id(%d) shall be in [0, 255].
[%s] %s is missing.
[%s] %s is invalid(%s).
[%s] upper and lower is same.
[%s] tdisp_function_id(%x) is not valid
```

**Possible causes:**
- A mandatory entry of `[Topology_x]` is missing or has an invalid value. For most of these errors the `[Topology_x]` section is ignored. If no topology is left, the tool stops with `Failed to parse topology.`
- A hexadecimal entry (`bus`, `segment`, `tdisp_function_id`) has no `0x` prefix. It is then read as missing.
- `path1` uses a port name that is not defined in `[Ports]` or `[Switch_x]`, or the format is wrong. The first element shall be `rootport_x`, the last `endpoint_y`, and switch hops are `switch_x:port_a-port_b`.

**Solutions:**
1. Fix the entry named in the first error line. The valid values are in the `[Topology_x]` table of your test category in the [ide_test.ini spec](./ide_test_ini.md#descriptions-of-sections).
2. Write hexadecimal values with `0x`, for example `bus = 0x1a`.
3. Run with `-l verbose`: the parsed sections are printed after a successful parse.

**See also:** [ide_test.ini Format](./ide_test_ini.md#format)

### Failed to parse configuration
**Symptom:**
```
Failed to parse configuration.
```
or, later, `[%s] configuratioin_%d is not valid.` In the log one of these lines comes first:
```
[%s] Invalid test_category. %s
[%s] type is missing.
[%s] Invalid type. %s
[%s] Duplicated configuration.
```

**Possible causes:**
- `category` is not one of `pcie-ide`, `cxl-ide`, `cxl-tsp`, `tdisp`, `spdm`, `multi-ide`. If `category` is not set, `pcie-ide` is used.
- `type` is missing for the `pcie-ide` or `tdisp` category.

**Solutions:**
1. Set `category` and `type` as described in the `[Configration_x]` table of your test category in the [ide_test.ini spec](./ide_test_ini.md#descriptions-of-sections).

**See also:** [Failed to parse topology](#failed-to-parse-topology)

### TestSuite_x section is missing or incorrect
**Symptom:**
```
Failed to parse test_suite.
TestSuite_x section is missing or incorrect.
```
In the log one of these lines comes first:
```
[%s] topology is missing.
[%s] topology_%d is not valid.
[%s] topology_%d type doesnot match test_suite.type
[%s] configuration is missing.
[%s] configuratioin_%d is not valid.
[%s] configuration_%d type doesnot match test_suite.type
[%s] configuration_%d category doesnot match test_suite.category
```

**Possible causes:**
- The tool runs in Pre-defined TestSuite mode (no `-s`) and the ini file has no valid `[TestSuite_x]` section.
- `topology` or `configuration` refers to a section that does not exist or was ignored because of an error.
- `type` or `category` of `[TestSuite_x]`, `[Topology_x]` and `[Configuration_x]` are different. For `cxl-ide`, `cxl-tsp` and `spdm` the type is always `link_ide`.

**Solutions:**
1. Add or fix the `[TestSuite_x]` section. Use the same `type` and `category` in the TestSuite, Topology and Configuration sections.
2. Or run one case in Tester designate mode: `-t <top_id> -c <config_id> -s <test_case>`.

**See also:** [ide_test.ini spec](./ide_test_ini.md#descriptions-of-sections), [Usage](./teeio_validator_usage.md#usage)

### Invalid dev/func in the Ports or Switch_x section
**Symptom:**
```
Invalid %s df. %s
[%s] Invalid %s df(%s).
```
A `TEEIO_ASSERT` line follows and the tool stops responding.

**Possible causes:**
- A `rootport_x`, `endpoint_x` or `port_x` value is not in the `dd.f` format (two hexadecimal digits, a dot, one hexadecimal digit). A full BDF such as `0000:1a:02.0` is not accepted.

**Solutions:**
1. Write only dev/func, for example `rootport_1 = 02.0` and `endpoint_1 = 00.0`. The bus comes from `bus` in `[Topology_x]`.

**See also:** [Descriptions of sections](./ide_test_ini.md#descriptions-of-sections), [The tool stops responding after a TEEIO_ASSERT line](#the-tool-stops-responding-after-a-teeio_assert-line)

### Invalid spdm_version
**Symptom:**
```
[%s] %s shall be auto or a version from 1.0 to 1.4. %s
```

**Possible causes:**
- `spdm_version` in `[Main]` is not `auto`, `1.0`, `1.1`, `1.2`, `1.3` or `1.4`.

**Solutions:**
1. Use one of the values above, or remove the entry to use `auto`.

**See also:** [Descriptions of sections](./ide_test_ini.md#descriptions-of-sections), [Requested SPDM version is rejected](#requested-spdm-version-is-rejected)

### Not implemented: peer2peer or selective_and_link_ide in pcie-ide tests
**Symptom:**
```
Not implemented - Open both root_port and upper_port for peer2peer connection.
Not implemented - find_free_rp_stream_index_and_ide_id for IDE_TEST_TOPOLOGY_TYPE_SEL_LINK_IDE
```
A `TEEIO_ASSERT` line follows and the tool stops responding.

**Possible causes:**
- `connection = peer2peer` is accepted by the ini parser, but the test groups do not implement it.
- `type = selective_and_link_ide` is not implemented for the `pcie-ide` category. The test group setup stops already when it initializes the device port.

**Solutions:**
1. Use `connection = direct` or `connection = switch`.
2. To set up Link IDE and Selective IDE streams together, use the `multi-ide` category (see [Run MULTI-IDE test cases](./teeio_validator_usage.md#run-multi-ide-test-cases)). Otherwise test `selective_ide` and `link_ide` separately.

**See also:** [MULTI-IDE Section settings](./ide_test_ini.md#multi-ide-section-settings)

## DOE and SPDM problems

### PCI DOE Extended Capability or SPDM data object is not found
**Symptom:** the test group setup shows `Initialize device port failed.` and the log contains one of:
```
Can not find PCI DOE Extended Cap!
PCI DOE Error bit is set and cannot be cleared.
PCI DOE DataObjectType(0x%02x) is not found.
```

**Possible causes:**
- The device has no DOE mailbox. SPDM is transported over PCI DOE only.
- The DOE Discovery response does not list DOE Discovery (`0x00`), SPDM (`0x01`) and Secured SPDM (`0x02`). All three are required.
- The DOE instance is in an error state that a DOE Abort does not clear.

**Solutions:**
1. Check the capability list with `sudo lspci -vvv -s <device BDF>`.
2. Enable `doe_log=1` to see the DOE Discovery response.
3. Reset the device (or reboot the system) to clear the DOE error state.

**See also:** [How to enable doe log?](./faq.md#how-to-enable-doe-log)

### DOE Error bit is set or the device does not respond
**Symptom:**
```
[device_doe_send_message] 'DOE Error' bit is set before sending message. Clear error bit and wait 1 second.
[device_doe_send_message] DOE error is found. Exiting!
[device_doe_send_message] 'DOE Error' bit is set. Send failedl. Clear error bit and wait 1 second.
[device_doe_receive_message] 'DOE Error' bit is set before receiving. Clear error bit and wait 1 second.
[device_doe_receive_message] 'DOE Error' bit is set. Quit the reading loop
[device_doe_receive_message] 'DOE Error' bit is set. Receive failed. Clear error bit and wait 1 second.
```
If the tool seems to hang during SPDM or IDE_KM, `doe_log=1` shows repeated lines:
```
[device_doe_send_message] 'DOE Busy' bit is not cleared! Waiting ...
[device_doe_receive_message] 'Data Object Ready' bit is not set! Waiting ...
```

**Possible causes:**
- The device firmware rejected the request (for example a malformed or unsupported data object) and set DOE Error.
- The device firmware does not answer. The send and receive loops poll the DOE Status register every 30 ms and wait for a very long time on purpose, so that slow debug devices can respond.

**Solutions:**
1. Run with `doe_log=1` and `libspdm_log=1` and check the last request that was sent.
2. Reset the device and try again. If the device does not respond, check it with the device vendor.

**See also:** [How to enable doe log?](./faq.md#how-to-enable-doe-log), [How to enable spdm log?](./faq.md#how-to-enable-spdm-log)

### SPDM connection fails
**Symptom:** the test group setup shows `Initialize spdm failed.` or `Spdm connect failed.` With `debug_level=info` the log contains one of:
```
libspdm_init_connection failed with 0x%x
libspdm_get_certificate (slot=%d) - %x
libspdm_start_session - %x
spdm_send_receive_get_measurement - %x
spdm_connect failed.
```

**Possible causes:**
- `libspdm_init_connection` fails in GET_VERSION, GET_CAPABILITIES or NEGOTIATE_ALGORITHMS. The requester offers:
  - asymmetric algorithms ECDSA P-384, ECDSA P-256 and RSASSA-3072, and ML-DSA-87 (SPDM 1.4),
  - hash algorithms SHA-384 and SHA-256,
  - DHE groups secp384r1 and secp256r1, and KEM ML-KEM-1024 (SPDM 1.4),
  - AEAD AES-256-GCM.

  The device supports none of them, or an SPDM version or capability that the requester cannot use.
- `libspdm_get_certificate` for slot 0 fails: the certificate chain cannot be retrieved or verified. See [Device certificate chain is rejected](#device-certificate-chain-is-rejected).
- `libspdm_start_session` fails in KEY_EXCHANGE or FINISH.
- GET_MEASUREMENTS fails although the device reports the measurement capability.
- A DOE problem (see [DOE Error bit is set or the device does not respond](#doe-error-bit-is-set-or-the-device-does-not-respond)).

**Solutions:**
1. Run with `debug_level=info` (or `verbose`) and `libspdm_log=1` and find the last SPDM request and the error response of the device.
2. Decode the status value. The layout of `libspdm_return_t` and the status codes are defined in libspdm `include/library/spdm_return_status.h` (in the `spdm-emu/libspdm` submodule).
3. Pin the SPDM version with `spdm_version` in `[Main]` if the device has problems with a newer version.
4. Run the `spdm` test category ([Run SPDM test cases](./teeio_validator_usage.md#run-spdm-test-cases)) to check the SPDM responder step by step.

**See also:** [How to enable spdm log?](./faq.md#how-to-enable-spdm-log), [SPDM test cases](./spdm_test/)

### Device certificate chain is rejected
**Symptom:** the test group setup shows `Spdm connect failed.` and, with `debug_level=info`:
```
libspdm_get_certificate (slot=%d) - %x
```

**Possible causes:**
- A device certificate contains a critical X.509 extension that the crypto library does not support, for example the DiceTcbInfo extension.
- The certificate chain is larger than `LIBSPDM_MAX_CERT_CHAIN_SIZE` (0x8000 bytes in `teeio-validator/include/spdm_lib_config.h`). Older builds used smaller limits (commits `bc4d0e5` and `9556b97` raised it).

**Solutions:**
1. Rebuild with `-DX509_IGNORE_CRITICAL=ON`, for example:
   ```
   cmake -DARCH=x64 -DTOOLCHAIN=GCC -DTARGET=Debug -DCRYPTO=mbedtls -DX509_IGNORE_CRITICAL=ON ..
   ```
2. Update to the latest `main` and rebuild.
3. If the chain is still too large, open an issue with the chain size.

**See also:** [How to support DiceTcbInfo extension?](./faq.md#how-to-support-dicetcbinfo-extension), [Unsupported critical X.509 extensions](./teeio_validator_build.md#unsupported-critical-x509-extensions)

### Requested SPDM version is rejected
**Symptom:**
```
Unsupported requested SPDM version: 0x%02x
Failed to request SPDM version 0x%02x: 0x%x
```
or the SPDM connection fails after `spdm_version` was set.

**Possible causes:**
- The bundled libspdm does not accept the version set in `spdm_version`.
- The device does not support the version set in `spdm_version`. With a fixed version the requester advertises only that version.
- SPDM 1.4 with ML-DSA-87 and ML-KEM-1024 needs the OpenSSL crypto backend.

**Solutions:**
1. Use `spdm_version=auto` (the default) to advertise all versions supported by the bundled libspdm. With `debug_level=info` the log shows `Negotiated SPDM version: ...`.
2. For the SPDM 1.4 PQC requester, build with `-DCRYPTO=openssl`.

**See also:** [SPDM 1.4 PQC requester](./teeio_validator_build.md#spdm-14-pqc-requester)

## PCIe IDE problems

### IDE_KM QUERY does not find the port_index of the device
**Symptom:** the test group setup shows `Query port_index for lower_port failed.` The log may contain:
```
pci_ide_km_query failed with status=0x%x
```

**Possible causes:**
- The device does not answer IDE_KM QUERY in the SPDM session.
- No port_index of the device reports the dev/func and bus of `endpoint_x` in QUERY_RESP.

**Solutions:**
1. Run with `debug_level=verbose` to see each `pci_ide_km_query result: ...` line, and compare dev_func/bus with `lspci`.
2. A warning `Port %d reports segment=0x%x, expected segment=0x%x. Skip segment check.` is expected for a device in a non-zero segment that reports segment 0. It is not an error.

**See also:** [Test for QUERY](./ide_test/IdeKmTestCase/1.Query.md)

### stream_id is already used
**Symptom:** the test group setup shows `Initialize root port failed.` and the log contains:
```
stream_id (%d) is already used.
```

**Possible causes:**
- An IDE stream with the same `stream_id` is enabled in the root port (KCBar stream_x or IDE Extended Capability). A previous run was interrupted before teardown, or another stream uses this ID.

**Solutions:**
1. Check the root port registers: `lside -f <ini> -t <top_id>`.
2. Clear the IDE registers of the topology: `setide -f <ini> -t <top_id> -c`.
3. Or use another `stream_id` in `[Topology_x]`.

**See also:** [General debugging tips](#general-debugging-tips)

### No free IDE Stream Register Block, KCBar stream or key/iv slot
**Symptom:**
```
Link IDE is not supported.
Selective IDE is not supported.
Failed to find free Link/Selective IDE Register Block.
Failed to find free Stream_x in KCBar.
Failed to find free key/iv slots.
```
During `Test.KeyRefresh`:
```
There is no empty key/iv slots for PCIE-IDE KeyRefresh.
```

**Possible causes:**
- The root port or the device does not support the IDE type in `type` (`link_ide` or `selective_ide`).
- All Link/Selective IDE Stream Register Blocks, KCBar stream_x blocks or key/iv slots are used by other enabled streams, for example streams left from an interrupted run.

**Solutions:**
1. Use the IDE type that both the root port and the device support (check the IDE capability with `lside` or `lspci -vvv`).
2. Clear streams left from an earlier run with `setide -f <ini> -t <top_id> -c`, or tear down the other streams.

**See also:** [Test for Selective IDE](./ide_test/IdeKmTestConfiguration/1.SelectiveIDE.md), [Test for Link IDE](./ide_test/IdeKmTestConfiguration/2.LinkIDE.md)

### KEY_PROG fails
**Symptom:**
```
pci_ide_km_key_prog failed with status=0x%x
pci_ide_km_key_prog failed with kp_ack_status=0x%x
```

**Possible causes:**
- A non-zero `kp_ack_status` means that the device rejected the key. Compare the value with the KP_ACK Status definition in the IDE_KM section of the PCIe Base Specification, for example an unsupported port index or a wrong stream ID.
- The SPDM session or the DOE transport failed (see [DOE and SPDM problems](#doe-and-spdm-problems)).

**Solutions:**
1. Run with `debug_level=info`. The log shows each `dev key_prog <KeySet>|<direction>|<substream> - sts=<status>` and the programmed key/IV.
2. Run the `KeyProg` test cases to find which parameter the device rejects.

**See also:** [Test for KEY_PROG](./ide_test/IdeKmTestCase/2.KeyProg.md), [IDE Key Byte Order](./key_byte_order.md)

### IDE stream does not reach the Secure state
**Symptom:**
```
RP ide_stream state is %x, expected %x.
EP ide_stream state is %x, expected %x.
upper_port ide is not enabled.
lower_port ide is not enabled.
KSetGo %s|RX|NPR failed with 0x%x
```
The `KSetGo` line can also show `RX|CPL`, `TX|PR`, `TX|NPR` or `TX|CPL`. A failure for `RX|PR` is printed only with `debug_level=info`.

**Possible causes:**
- K_SET_GO failed for one of the sub-streams, so the device did not start the key set.
- The IDE stream is not enabled in the root port or the device.
- The Selective IDE RID/Address Association registers do not match the device. In Flit Mode the device captures its segment from configuration requests. Some devices do not implement Link Status 2 correctly; then the log shows `Lower port PCIE Flit Mode Not Enabled or Segment Not Captured.` and the tool uses the root port segment.

**Solutions:**
1. Check the state with `lside -f <ini> -t <top_id>`: Secure is `0010b`.
2. Run with `debug_level=info` and check the first failing IDE_KM message.
3. Run the `KSetGo` test cases to isolate the problem.

**See also:** [How I know if the IDE is properly set up?](./faq.md#how-i-know-if-the-ide-is-properly-set-up), [Test for K_SET_GO](./ide_test/IdeKmTestCase/3.KSetGo.md)

### Traffic fails although the IDE stream is Secure
**Symptom:** the IDE stream is Secure after setup, but traffic on the stream fails, or the register dump shows an integrity check failure:
```
    stream_status : %08x (state=%x, recv_intg_check_fail_msg=%x)
```

**Possible causes:**
- The device interprets the Key/IV bytes in the IDE_KM KEY_PROG message in a different byte order than the root port. Then both sides use different keys, so the integrity checks fail although both reached the Secure state. *This is a typical cause, not the only one.*
- The traffic does not use the stream (for example a different TC, or an address outside the Selective IDE address range).

**Solutions:**
1. Compare the device implementation with [IDE Key Byte Order](./key_byte_order.md), sections [PCIE IDE_KM KEY_PROG message](./key_byte_order.md#pcie-ide_km-key_prog-message) and [Intel Root Complex PCIE Key/IV register](./key_byte_order.md#intel-root-complex-pcie-keyiv-register).
2. Run with `-k` (fixed IDE key, for debug only) so that the key programmed in the device can be compared with the key in the log.
3. Generate traffic as described in [run_traffic](./run_traffic.md).

**See also:** [How to run traffic in IDE Stream?](./faq.md#how-to-run-traffic-in-ide-stream)

### The test waits for a key press
**Symptom:** the tool prints one of these lines and does not continue:
```
ide_stream is setup. Press any key to continue.
Press 'q' to quit test or any other keys to key_refresh. (Current KeySet is %d. Current Rounds %d).
Press 'q' to quit test or any other keys to key_refresh.
```

**Possible causes:**
- This is expected. `Test.IdeStream` keeps the stream up until a key is pressed, so that traffic can be run. `Test.KeyRefresh` waits for a key before each key refresh.

**Solutions:**
1. Run the traffic, then press a key (`q` to quit `Test.KeyRefresh`).
2. For PCIe IDE `Test.KeyRefresh` without interaction, use `-n <test_rounds>` and `-e <test_interval>` together.

**See also:** [How to do KeyRefresh stress test?](./faq.md#how-to-do-keyrefresh-stress-test), [run_traffic](./run_traffic.md)

### flit_mode_disable configuration is not supported
**Symptom:** with `flit_mode_disable=1` in `[Configuration_x]` the log contains:
```
Upper Port DLL Active Reporting Not Supported
Flit mode not enabled on upper port.
```
and the configuration is reported as not supported.

**Possible causes:**
- The root port does not support Data Link Layer Link Active Reporting, or the link is not in Flit Mode. The configuration needs both.

**Solutions:**
1. Run this configuration only on a link that trains in Flit Mode, and with a root port that supports DLL Link Active Reporting.
2. Otherwise remove `flit_mode_disable` from `[Configuration_x]`.

**See also:** [PCIE-IDE Section settings](./ide_test_ini.md#pcie-ide-section-settings)

### The link does not come back with flit_mode_disable
**Symptom:** with `flit_mode_disable=1` in `[Configuration_x]` the log contains:
```
DLL Link Active is not 1 after 2000 ms. PCIE Link Status: 0x1801
Failed to restore Flit Mode. The link to the device may be down.
```
or
```
device does not respond to Configuration Requests after 1000 ms.
IDE Capability reads 0xffffffff. The device does not respond.
```
The following cases are skipped and the results are printed.

**Possible causes:**
- The link does not train again after Link Disable, or the device does not train without Flit Mode. Link Status bit 11 (Link Training) set and bit 13 (Data Link Layer Link Active) clear show that the link is still in training.
- The device does not respond after the link down, which resets it.

**Solutions:**
1. Check the link with `lspci -s <rootport_bdf> -vvv | grep LnkSta`.
2. If the link stays down, power-cycle the device and reboot the host.
3. Otherwise remove `flit_mode_disable` from `[Configuration_x]`.

**See also:** [PCIE-IDE Section settings](./ide_test_ini.md#pcie-ide-section-settings)

## TDISP problems

### TDISP requests fail in test case setup
**Symptom:** test cases are skipped and the log contains lines such as:
```
tdisp_test_lock_interface_1_setup get_version failed.
tdisp_test_lock_interface_1_setup get_capabilities failed.
```
If the SPDM setup fails in the TDISP test group, a `TEEIO_ASSERT` line is printed and the tool stops responding.

**Possible causes:**
- `tdisp_function_id` in `[Topology_x]` does not match the FUNCTION_ID of the TDI on the device. The default is `0x0`. Bits 15:0 are the Requester ID, bits 23:16 the Requester Segment and bit 24 Requester Segment Valid.
- The device does not support TDISP or the TDISP version requested.
- SPDM connection failure (see [SPDM connection fails](#spdm-connection-fails)).

**Solutions:**
1. Set `tdisp_function_id` to the function hosting the TDI, for example the Requester ID (bus/dev/func) of the device in hexadecimal.
2. Run `Version` and `Capabilities` cases first.

**See also:** [TDISP Section settings](./ide_test_ini.md#tdisp-section-settings), [Run TDISP test cases](./teeio_validator_usage.md#run-tdisp-test-cases), [TDISP Version test](./tdisp_test/TdispTestCase/1.TdispVersion.md)

## CXL-IDE problems

### CXL DVSEC or CXL IDE Capability is not found
**Symptom:** the test group setup shows `Initialize device port failed.` or `Initialize root port failed.` and the log contains one of:
```
Find CXL DVSECs failed.
Check CXL DVSECs failed.
Cannot find REGISTER LOCATOR DVSEC!
Map CXL.memcache reg block failed.
Cannot find CXL IDE Capability!
CXL DVSEC for CXL Devices is not found.
```
or, after CXL Query, `CXL IDE is not supported by device.`

**Possible causes:**
- The device or the root port is not a CXL port, or `rootport_x`/`endpoint_x` points to another function.
- The CXL.cachemem component registers do not contain a CXL IDE Capability.
- The device reports CXL IDE Capable = 0 in the CXL IDE Capability of QUERY_RESP.

**Solutions:**
1. Check the DVSECs with `sudo lspci -vvv -s <BDF>` and with `debug_level=info` (`Dump CXL DVSECs`).
2. Use a CXL device and root port that support CXL.cachemem IDE.

**See also:** [Run CXL-IDE Stream cases](./teeio_validator_usage.md#run-cxl-ide-stream-cases), [CXL-IDE Section settings](./ide_test_ini.md#cxl-ide-section-settings)

### Check and enable IDE mode failed
**Symptom:** the test group setup shows `Check and enable IDE mode failed.` With `debug_level=info` the log shows `ide_mode(%s) supported=%d`. A wrong value in the ini file shows:
```
Invalid cxl_ide_mode value: %s
```

**Possible causes:**
- The root port or the device does not support the CXL IDE mode in `cxl_ide_mode` (`containment` is the default).
- `cxl_ide_mode` is not `containment` or `skid`.

**Solutions:**
1. Set `cxl_ide_mode` in `[Configuration_x]` to a mode that both sides support. The supported modes are in `rootport cxl_ide_cap=` and `endpoint cxl_ide_cap=` of the log.

**See also:** [CXL-IDE Section settings](./ide_test_ini.md#cxl-ide-section-settings)

### CXL GET_KEY is not supported
**Symptom:**
```
CXL GET_KEY is not supported.
```
In `KeyProg.7`:
```
Returned IV from GET_KEY is NOT [80 00 00 00] which is required by Intel RootPort in current stage.
```

**Possible causes:**
- `cxl_get_key=1` is set in `[Configuration_x]`, but QUERY_RESP reports neither IDE Key Generation Capable nor IV Generation Capable.
- The device generated an IV in GET_KEY whose first 4 bytes are not `80 00 00 00`.

**Solutions:**
1. Set `cxl_get_key=0` (the default) if the device cannot generate keys. The host then generates the keys.
2. For the IV, compare the device implementation with [CXL IDE_KM KEY_PROG message](./key_byte_order.md#cxl-ide_km-key_prog-message).

**See also:** [CXL.cachemem IDE Key Refresh](./cxl_ide_key_refresh.md), [CXL GET_KEY test](./cxl_ide_test/CxlIdeKmTestCase/5.CxlGetKey.md)

### CXL IDE Status is not Secure after setup or key refresh
**Symptom:**
```
%s: Rx IDE Status is 0x%x (%s), expected 0x%x (%s).
%s: Tx IDE Status is 0x%x (%s), expected 0x%x (%s).
%s: Rx Error Status is 0x%x (%s).
%s: Unexpected IDE.Stop Received is set.
```
or an IDE_KM error such as `cxl_ide_km_key_prog RX failed with status=0x%08x` or `cxl_ide_km_key_set_go TX failed with status=0x%08x`.

**Possible causes:**
- KEY_PROG or K_SET_GO failed for one direction.
- The device and the root port use different keys or IVs (for example a byte order mismatch). The Rx Error Status text names the failure, for example `Integrity failure on received secure traffic`.
- The key refresh flow on the device does not follow the expected order.

**Solutions:**
1. Run with `debug_level=info` to find the first failing IDE_KM message.
2. Compare the device implementation with [IDE Key Byte Order](./key_byte_order.md) and the flow in [CXL.cachemem IDE Key Refresh](./cxl_ide_key_refresh.md).
3. Run the `KeyProg`, `KSetGo` and `KSetStop` cases one by one.

**See also:** [CXL-IDE test cases](./cxl_ide_test/)

### ide_stop configuration stops with Not implemented
**Symptom:** with `ide_stop=1` in a `cxl-ide` `[Configuration_x]`:
```
Not implemented - cxl_ide_test_config_ide_stop_support
```
A `TEEIO_ASSERT` line follows and the tool stops responding.

**Possible causes:**
- The `ide_stop` configuration is accepted by the ini parser but not implemented.

**Solutions:**
1. Remove `ide_stop` from `[Configuration_x]` or set `ide_stop=0`.

**See also:** [The tool stops responding after a TEEIO_ASSERT line](#the-tool-stops-responding-after-a-teeio_assert-line)

## CXL-TSP problems

### CXL-TSP test group setup fails
**Symptom:** the test group setup shows `Scan device failed.`, `Initialize device port failed.`, `Initialize root port failed.` or `Spdm connect failed.`, or a test case logs:
```
%s: cxl_tsp_get_version failed with  status=0x%x
%s: cxl_tsp_get_capabilities failed with  status=0x%x
```

**Possible causes:**
- The same port and SPDM problems as for CXL-IDE (see [CXL-IDE problems](#cxl-ide-problems) and [DOE and SPDM problems](#doe-and-spdm-problems)). If `spdm_client_init` fails, a `TEEIO_ASSERT` line is printed and the tool stops responding.
- The device does not support the CXL TSP requests.
- The sections are not set up for CXL-TSP (`category = cxl-tsp`, `type = link_ide`).

**Solutions:**
1. Fix the setup step that is named in the group result.
2. Check the sections against the [CXL-TSP Section settings](./ide_test_ini.md#cxl-tsp-section-settings).

**See also:** [Get Target TSP Version test](./tsp_test/TspTestCase/1.GetTargetTspVersionResponse.md)

### CXL-TSP cases fail after LockConfiguration
**Symptom:** after a `LockConfiguration` case the tool prints:
```
If there are some other CXL TSP test cases, the device shall be first reset.
Press any key to continue.
```
and the next CXL-TSP cases fail.

**Possible causes:**
- The TSP configuration of the device is locked. The other cases need an unlocked device.

**Solutions:**
1. Reset the device before running other CXL-TSP cases.
2. Run `LockConfiguration` as the last case or in a separate run.

**See also:** [LockTargetTspConfigurationResponse](./tsp_test/TspTestCase/6.LockTargetTspConfigurationResponse.md)

## MULTI-IDE problems

### Invalid streams entry in Topology_x
**Symptom:** one of:
```
[%s] Invalid stream (%s). Expected <type>:<stream_id>[:tc=<0-7>][:addr=<base>-<limit>].
[%s] Invalid stream type (%s).
[%s] Duplicated stream_id (%lu).
[%s] stream_id of %s shall be 0.
[%s] Only one cxl_cm_ide stream is supported.
[%s] link_ide:%d and link_ide:%lu use the same tc (%d). Link IDE streams shall use different TCs.
[%s] selective_ide:%d and selective_ide:%lu use the same tc (%d). Selective IDE streams to one device shall use different TCs.
[%s] streams is missing in topology_%d.
[%s] connection of topology_%d shall be direct.
```

**Possible causes:**
- The `streams` entry breaks a rule of the MULTI-IDE topology: format, stream type, unique stream IDs, TC per stream type, one `cxl_cm_ide` stream with stream ID 0, direct connection.

**Solutions:**
1. Fix `streams` as described in [MULTI-IDE Section settings](./ide_test_ini.md#multi-ide-section-settings), for example `streams = link_ide:1,selective_ide:2,cxl_cm_ide:0`.

**See also:** [Run MULTI-IDE test cases](./teeio_validator_usage.md#run-multi-ide-test-cases), [sample multi_ide.ini](./sample_ini/multi_ide.ini)

### Not enough free IDE resources
**Symptom:** the test group setup shows `Not enough free IDE resources.` and the log contains one of:
```
stream_id (%d) of %s is already used.
%d link_ide streams need as many free Link IDE Stream Register Blocks. Rootport has %d, device has %d.
%d selective_ide streams need as many free Selective IDE Stream Register Blocks. Rootport has %d, device has %d.
%d PCIE/CXL.io streams need as many free stream_x in rootport KCBar. It has %d.
%d PCIE/CXL.io streams need as many free key/iv slot groups (3 slots each) in rootport KCBar. It has %d.
```
or the configuration check logs `%s is not supported.` for a stream.

**Possible causes:**
- `streams` lists more streams of a type than the root port or the device can set up.
- Streams from an interrupted run are still enabled.
- The root port or the device does not support a stream type in `streams`.

**Solutions:**
1. Reduce the number of streams of that type.
2. Clear the IDE registers left from an earlier run: `setide -f <ini> -t <top_id> -c`.
3. List only stream types that both sides support.

**See also:** [MULTI-IDE Section settings](./ide_test_ini.md#multi-ide-section-settings), [MultiStream test cases](./multi_ide_test/MultiIdeTestCase/1.MultiStream.md)

### addr of a selective_ide stream is outside the device memory window
**Symptom:** the test group setup shows `addr of a selective_ide stream is outside the device memory window.` and the log contains:
```
[Topology_%d] addr 0x%llx-0x%llx of %s is outside the device memory window 0x%llx-0x%llx.
```

**Possible causes:**
- The `addr=base-limit` attribute of a `selective_ide` stream is not inside the memory window of the device.

**Solutions:**
1. Use a range inside the window printed in the message. `base` shall be 1 MB aligned and `limit` shall end with `fffff`.
2. Or remove `addr` to use the whole device memory window.

**See also:** [MULTI-IDE Section settings](./ide_test_ini.md#multi-ide-section-settings)

## Still stuck?

1. Search the [Issues](https://github.com/intel/tee-io-validator/issues) for the same or a similar problem.
2. If there is none, open a new issue at https://github.com/intel/tee-io-validator/issues. Attach the information listed in [General debugging tips](#general-debugging-tips).
