# TEE-IO Device Validation Utility FAQ

This FAQ is for anyone interested in TEE-IO Device Validation Utility. The goal is for answers to be short & correct, but not necessarily complete. The [doc](../doc/) contains more in-depth articles.

If you find anything missing or incorrect in the FAQ, feel free to create an issue or PR.

## Questions List
- [What is TEE-IO Device Validation Utility?](#what-is-tee-io-device-validation-utility)

- [What should I do if some issue is found?](#what-should-i-do-if-some-issue-is-found)

- [What should I do if I want some new feature?](#what-should-i-do-if-i-want-some-new-feature)

- [How to setup build environment?](#how-to-setup-build-environment)

- [How to build binaries?](#how-to-build-binaries)

- [How to support DiceTcbInfo extension?](#how-to-support-dicetcbinfo-extension)

- [What is ide_test.ini in TEE-IO Device Validation Utility?](#what-is-ide_testini-in-tee-io-device-validation-utility)

- [Can I setup multiple Link/Selective IDE Streams with one ide_test.ini?](#can-i-setup-multiple-linkselective-ide-streams-with-one-ide_testini)

- [How I know if the IDE is properly set up](#how-i-know-if-the-ide-is-properly-set-up)

- [What I should do if I find test fail?](#what-i-should-do-if-i-find-test-fail)

- [Where can I find solutions to common problems?](#where-can-i-find-solutions-to-common-problems)

- [How I know if the test is pass or fail?](#how-i-know-if-the-test-is-pass-or-fail)

- [Where to check the ouput log?](#where-to-check-the-ouput-log)

- [How to set debug level?](#how-to-set-debug-level)

- [How to enable spdm log?](#how-to-enable-spdm-log)

- [How to enable doe log?](#how-to-enable-doe-log)

- [What is the recommended setup for debugging?](#what-is-the-recommended-setup-for-debugging)

- [How to do KeyRefresh stress test?](#how-to-do-keyrefresh-stress-test)

- [How to run traffic in IDE Stream?](#how-to-run-traffic-in-ide-stream)

- [How to setup a CXL-IDE stream between host and device?](#how-to-setup-a-cxl-ide-stream-between-host-and-device)

- [How to enable support for segment different than 0?](#how-to-enable-support-for-segment-different-than-0)

### What is TEE-IO Device Validation Utility?
Intel TDX Connect adds “device” to TEE scope. “Device” need to follow standard protocols (SPDM, IDE, TDISP) to communicate with Intel Root Port and Intel TDX TSM. 
TEE-IO Device Validation Utility is proposed to validate the interoperability of standard protocols (SPDM/IDE/TDISP) between the device and Intel component.

### What should I do if some issue is found?
1. Seach at [Issues](https://github.com/intel/tee-io-validator/issues) to see if same or similar issue is submitted.
2. If that is not the case, submit an issue and we will investigate it.

### What should I do if I want some new feature?
1. Seach at [Issues](https://github.com/intel/tee-io-validator/issues) to see if same or similar new feature is submitted.
2. If that is not the case, submit the feature request and we will investigate it. Please add [Feature Request] as the prefix in the title.

### How to setup build environment?
Refer to [teeio_validator_build](./teeio_validator_build.md/#setup-build-environment) for detailed steps.

### How to build binaries?
Refer to [teeio_validator_build](./teeio_validator_build.md/#build-binaries) for detailed steps.

### How to support DiceTcbInfo extension?
Refer to [teeio_validator_build](./teeio_validator_build.md/#DiceTcbInfo-extension-support) for detailed CMake command.

### How to run TEE-IO Device Validation Utility?
Refer to [teeio_validator_usage](./teeio_validator_usage.md) for detailed steps.

### What is ide_test.ini in TEE-IO Device Validation Utility?
TEE-IO Device Validation Utility reads ide_test.ini to get the information, such as root port dev/func, endpoint dev/func, topology, etc. Refer to [ide_test.ini](./ide_test_ini.md) for detailed information.

### Can I setup multiple Link/Selective IDE Streams with one ide_test.ini?
Refer to [Issue#21](https://github.com/intel/tee-io-validator/issues/21)

### How I know if the IDE is properly set up?
#### For Link IDE

According to PCIE Specification 7.9.26.4.2 Link IDE Stream Status Register
> Bit[3:0] Link IDE Stream State
>
> When Link IDE Stream Enable is Set, this field indicates the state of the Port.
>
> | Encodings | Description |
> | - | - |
> | 0000b  | Insecure |
> | 0010b  | Secure |
> | Others | Reserved – Software must handle reserved values as indicating unknown state |

When Link IDE Stream Enabled, and the Link IDE Stream State is `0010b` (Secure state), means Link IDE is properly set up.

#### For Selective IDE

It is similar with Link IDE accroding to 7.9.26.5.3 Selective IDE Stream Status Register

### What I should do if I find test fail?
- Check if the tool is running with root privileges.
- Check if the command options are correctly set. Refer to [teeio_validator_usage](./teeio_validator_usage.md) for detailed information.
- Check if the ide_test.ini is correctly set. Refer to [ide_test.ini](./ide_test_ini.md) for detailed information.
- Check if the devices are correctly connected. Use **lspci -t** to list the PCIe device tree.
- Check if the devices has enabled DiceTcbInfo. If it does, refer to [How to support DiceTcbInfo extension?](#how-to-support-dicetcbinfo-extension).
- Set "**debug_level=info**" in ide_test.ini and run **TEE-IO Device Validtion Utility** again. Then check the output log to see what happened. If that is not enough, refer to [What is the recommended setup for debugging?](#what-is-the-recommended-setup-for-debugging).
- Look up the error message in [troubleshooting](./troubleshooting.md).
- If all above cannot solve the problem, refer to [What should I do if some issue is found?](#what-should-i-do-if-some-issue-is-found). Remeber to provide the **ide_test.ini/command line/logs** to help us to investigate the issue.

### Where can I find solutions to common problems?
Refer to [troubleshooting](./troubleshooting.md). It lists common error messages with their possible causes and solutions.

### How I know if the test is pass or fail?
TEE-IO Device Validation Utility prints out the test result in 2 parts: details and summary. 
Below is an example which run the test of CXL-IDE.Query and CXL-IDE.GetKey.
```
Print detailed results.
TestSuite_1 (cxl-ide)
  Configuration_1 (default)
    TestGroup (Query) - setup pass
      TestCase Query.1: pass
          Assertion1.1.1: - pass sizeof(CxlIdeKmMessage) = 0x28
          Assertion1.1.2: - pass CxlIdeKmMessage.ObjectID = 0x1
          Assertion1.1.3: - pass CxlIdeKmMessage.PortIndex = 0x0
          Assertion1.1.4: - pass CxlIdeKmMessage.MaxPortIndex = 0x0
          Assertion1.1.5: - pass CxlIdeKmMessage.DevFunc = 0x0 && CxlIdeKmMessage.Bus = 0x20 && CxlIdeKmMessage.Segment = 0x0
          Assertion1.1.6: - pass CxlIdeKmMessage.CXL_IDE_Capability_Version = 0x1
      TestCase Query.2: skipped
    TestGroup (Query) - teardown pass

    TestGroup (GetKey) - setup pass
      TestCase GetKey.1: pass
        port_index = 0x00
          Assertion5.1.1: - pass sizeof(CxlIdeKmMessage) = 0x33
          Assertion5.1.2: - pass CxlIdeKmMessage.ObjectID = 0x8
          Assertion5.1.3: - pass CxlIdeKmMessage.PortIndex = 0x0
          Assertion5.1.4: - pass CxlIdeKmMessage.StreamID = 0x0
          Assertion5.1.5: - pass CxlIdeKmMessage.key_sub_stream = 0x80
    TestGroup (GetKey) - teardown pass

Print summary results.
TestSuite_1 (cxl-ide) - pass: 11, fail: 0
  Configuration_1 (default)
    TestGroup (Query) - pass: 6, fail: 0
      TestCase Query.1: pass (pass: 6, fail: 0)
      TestCase Query.2: skipped (pass: 0, fail: 0)

    TestGroup (GetKey) - pass: 5, fail: 0
      TestCase GetKey.1: pass (pass: 5, fail: 0)
```

### Where to check the ouput log?
TEE-IO Device Validation Utility prints every message to the console and writes the same text to **teeio_log_\<timestamp\>.txt** (e.g. teeio_log_2024-04-17_21-23-38.txt) in the current directory. Each run creates a new file, but a run started in the same second as the previous one overwrites its file. The first lines are the tool version and the full command line.

The messages of the tool start with a timestamp. Messages controlled by `debug_level` also show their level, e.g. `[2024-04-17 21:23:38.123][error] ...`. Only an assertion message (`TEEIO_ASSERT: ...` or `LIBSPDM_ASSERT: ...`) goes to the console and not to the file.

See also [Issue#30](https://github.com/intel/tee-io-validator/issues/30#issuecomment-2046467274).

### How to set debug level?
The levels, from the least to the most output, are `error`, `warn`, `info` and `verbose`. A level also prints the messages of all levels before it. The default is `warn`.

Set the level in one of 2 ways:
- `debug_level` in the `[Main]` section of ide_test.ini:
  ```ini
  [Main]
  debug_level=info
  ```
- `-l <level>` on the command line, e.g. `teeio_validator -f ide_test.ini -l info`.

`-l` overrides `debug_level` in ide_test.ini. `-l` is applied already while ide_test.ini is parsed, `debug_level` only after that. The value is case-sensitive: an unknown value (e.g. `INFO` or `debug`) silently selects `warn`, also when it is given with `-l`. `lside` and `setide` accept only `-l`.

See also [Issue#30](https://github.com/intel/tee-io-validator/issues/30#issuecomment-2046469418).

### How to enable spdm log?
Set `libspdm_log=1` in the `[Main]` section of ide_test.ini. The tool then prints the info and error messages of libspdm, e.g. each SPDM request and response with its name, size and hex dump. These messages do not depend on `debug_level` and have no timestamp. The default is `0`.
```ini
[Main]
libspdm_log=1
```

See also [Issue#57](https://github.com/intel/tee-io-validator/issues/57#issuecomment-2116503580).

### How to enable doe log?
Set `doe_log=1` in the `[Main]` section of ide_test.ini. The tool then prints the DOE mailbox steps (Busy, Go, Data Object Ready), the data objects read from the mailbox and the data object types found by DOE Discovery. The default is `0`. The DOE log uses `debug_level`: set at least `info`. The data objects written to the mailbox are printed only with `verbose`.

Set `pci_log=1` to also print every 16-bit and 32-bit PCI configuration space read and write of the ports opened by the tool (`PCI_READ32`, `PCI_WRITE32`, ...). It needs `debug_level=verbose`.
```ini
[Main]
debug_level=verbose
doe_log=1
pci_log=1
```

See also [Issue#94](https://github.com/intel/tee-io-validator/issues/94#issuecomment-2192973993).

### What is the recommended setup for debugging?
For a full debug run, use this `[Main]` section in ide_test.ini:
```ini
[Main]
debug_level=verbose
libspdm_log=1
doe_log=1
pcap_enable=1
```

Recommended steps:
1. Start with `debug_level=info` (or `-l info`). Many failure reasons are printed only at `info`, e.g. why a test group setup failed (`... failed at test_group->setup().`) or why a test case was skipped (`... setup failed. So skipped.`). See [How to set debug level?](#how-to-set-debug-level).
2. Only if that is not enough, switch to `verbose` and add `libspdm_log=1` and `doe_log=1`. The log gets big with them. See [How to enable spdm log?](#how-to-enable-spdm-log) and [How to enable doe log?](#how-to-enable-doe-log).
3. Set `pcap_enable=1` to capture every DOE message that is sent and received in **teeio_pcap_\<timestamp\>.pcap** in the current directory.
4. Use `lside -f ide_test.ini -t <top_id>` to list the IDE registers of the ports in a topology. Use `setide -f ide_test.ini -t <top_id> -c` to clear them, e.g. after a run that stopped in the middle.
5. Use `-k` only for debugging. With `-k`, the tool programs a fixed IDE key instead of a random one when it sets up a PCIe IDE or CXL-IDE stream: every key byte is `0x11` for the TX direction and `0x22` for the RX direction. For CXL-IDE, `-k` also uses the default IV and does not get the key from the device with CXL GET_KEY. Test cases that generate their own keys, e.g. some KeyProg cases, still use random keys.

For the information to attach to an issue report, refer to [General debugging tips](./troubleshooting.md#general-debugging-tips).

### How to do KeyRefresh stress test?
TEE-IO Device Validation Utility provides the stress test feature for KeyRefresh. Refer to [Issue#254](https://github.com/intel/tee-io-validator/issues/254#issuecomment-2722989688)

### How to run traffic in IDE Stream?
Refer to [run_traffic](./run_traffic.md)

### How to setup a CXL-IDE stream between host and device?
Refer to [Run CXL-IDE Stream cases](./teeio_validator_usage.md#run-cxl-ide-stream-cases)

### How to enable support for segment different than 0?
Refer to `[Topology_x]` field description in [ide_test_ini](./ide_test_ini.md#pcie-ide-section-settings), for example:

Add `segment` field in `[Topology_x]`
```
[Topology_1]
type            = selective_ide
connection      = direct
bus             = 0x1a
segment         = 0x1             ; use segment 0x1
path1           = rootport_1,endpoint_1
stream_id       = 1
```