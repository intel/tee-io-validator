# ide_test.ini spec

**TEE-IO Device Validation Utility** reads ide_test.ini to get the information, such as root port dev/func, endpoint dev/func, topology, etc. Its structure refers to [IdeKmTestCase](../doc/ide_test/IdeKmTestCase), [IdeKmTestConfiguration](../doc/ide_test/IdeKmTestConfiguration) and [IdeKmTestTopology](../doc/ide_test/IdeKmTestTopology)

There are 6 sections in the ide_test.ini.
1. Main
2. Ports
3. Switch_x (x is in [1,16])
4. Topology_x (x is in [1,16])
5. Configuration_x (x is in [1,32])
6. TestSuite_x (x is in [1,32])

## Format
```
[SectionName]
EntryName=EntryValue

    Where:
      1) SectionName is an ASCII string. The valid format is [A-Za-z0-9_]+
      2) EntryName is an ASCII string. The valid format is [A-Za-z0-9_]+
      3) EntryValue can be:
         3.1) an ASCII String. The valid format is [A-Za-z0-9_.,:]+
         3.2) a GUID. The valid format is xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx, where x is [A-Fa-f0-9]
         3.3) a decimal value. The valid format is [0-9]+
         3.4) a hexadecimal value. The valid format is 0x[A-Fa-f0-9]+
      4) '#' or ';' can be used as comment at anywhere.
      5) TAB(0x20) or SPACE(0x9) can be used as separator.
      6) LF(\n, 0xA) or CR(\r, 0xD) can be used as line break.
```

## Descriptions of sections
[Main]
|Entry|Value|Default|Mandatory|Comment|
|------|------|------|------|------|
| pci_log|0/1 |0 | O | enable pci log if 1|
| libspdm_log|0/1 |0 | O | enable libspdm log if 1|
| debug_level | verbose/info/warn/error | warn | O | debug level|
| pcap_enable | 0/1 | 0 | O | enable pcap capture if 1|
| doe_log|0/1 |0 | O | enable doe log if 1|
| spdm_version | auto/1.0/1.1/1.2/1.3/1.4 | auto | O | select the SPDM version advertised by the requester|
| pqc_asym_algo | none/ML_DSA_44/ML_DSA_65/ML_DSA_87/SLH_DSA_SHA2_128S/... | none | O | PQC signature algorithm offered in SPDM conformance tests; must be supported by the build; no effect with SPDM-Responder-Validator 4.0.0 (see teeio_validator_build.md) |
| kem_alg | none/ML_KEM_512/ML_KEM_768/ML_KEM_1024 | none | O | PQC KEM offered in SPDM conformance tests; must be supported by the build; no effect with SPDM-Responder-Validator 4.0.0 (see teeio_validator_build.md) |

[Ports]
|Entry|Value|Default|Mandatory|Comment|
|------|------|------|------|------|
|rootport_x|dev/func string| |M|For example 02.0. **x** in [1, 16]|
|endpoint_y|dev/func string||M|For example 00.0. **y** in [1, 16]|

[Switch_x]
|Entry|Value|Default|Mandatory|Comment|
|------|------|------|------|------|
|port_y|dev/func string||M|For example 00.0. **y** in [1, 16]|

**TEE-IO Device Validation Utility** supports multiple test categories.
- [PCIE-IDE Test](../doc/ide_test/)
- [TDISP Test](../doc/tdisp_test/)
- [CXL-IDE Test](../doc/cxl_ide_test/)
- [CXL-TSP Test](../doc/tsp_test/)
- [SPDM Test](../doc/spdm_test/)
- [MULTI-IDE Test](../doc/multi_ide_test/)

Settings of **Topology** / **Configuration** / **TestSuite** are different.

- [PCIE-IDE Section settings](#pcie-ide-section-settings)
- [TDISP Section settings](#tdisp-section-settings)
- [CXL-IDE Section settings](#cxl-ide-section-settings)
- [CXL-TSP Section settings](#cxl-tsp-section-settings)
- [SPDM Section settings](#spdm-section-settings)
- [MULTI-IDE Section settings](#multi-ide-section-settings)
- [Peer to peer topology](#peer-to-peer-topology)

### PCIE-IDE Section settings
[Topology_x]
|Entry|Value|Default|Mandatory|Comment|
|------|------|------|------|------|
|type|string||M|available values are: **selective_ide, link_ide, selective_and_link_ide**|
|connection|string||M|available values are: **direct, switch, peer2peer**. peer2peer requires type **selective_ide**|
|segment|hex||M|The segment which rootport is connected to. For example 0x0000|
|bus|hex||M|The bus which rootport is connected to. For example 0x1a|
|path1|string||M|rootport_x to endpoint_y. Each ports are separated by ‘,’. For example: rootport_1,switch_1:port_1-port_2,endpoint_2. <br/>In peer2peer it ends at the stream partner. See [Peer to peer topology](#peer-to-peer-topology)|
|path2|string||O|rootport_x to endpoint_y. Each ports are separated by ‘,’. For example: rootport_1,switch_1:port_1-port_3,endpoint_3. <br/>**Note: path2 is mandatory in the connection of peer2peer and invalid in the other connections. It ends at the device under test**|
|stream_id|number|0|O|it shall be in [0, 255]. Decimal (for example 16) or hex with the 0x prefix (for example 0x10) is accepted|

[Configration_x]
|Entry|Value|Default|Mandatory|Comment|
|------|------|------|------|------|
|type|string||M|available values are **selective_ide, link_ide, selective_and_link_ide**|
|category|string|pcie-ide|O|must be **pcie-ide**|
|default|0/1|1|O||
|switch|0/1|0|O||
|partial_header_encryption|0/1|0|O||
|pcrc|0/1|0|O||
|aggregation|0/1|0|O||
|selective_ide_for_configuration|0/1|0|O||
|tee_limited_stream|0/1|0|O||
|flit_mode_disable|0/1|0|O||

[TestSuite_x]
|Entry|Value|Default|Mandatory|Comment|
|------|------|------|------|------|
|type|string||M|available values are: **selective_ide, link_ide, selective_and_link_ide**|
|category|string|pcie-ide|O|must be **pcie-ide**|
|topology|number||M|Topology_x|
|configuration|number||M|Configuration_x|
|query|string||O|numbers separated by comma.<br> For example **1,2** means Cases1 and Cases2 in [Query.md](../doc/ide_test/IdeKmTestCase/1.Query.md)|
|KeyProg|string||O|numbers separated by comma.<br> For example **1,2** means Cases1 and Cases2 in [keyProg.md](../doc/ide_test/IdeKmTestCase/2.keyProg.md)|
|KSetGo|string||O|numbers separated by comma.<br> For example **1,2** means Cases1 and Cases2 in [KSetGo.md](../doc/ide_test/IdeKmTestCase/3.KSetGo.md)|
|KSetStop|string||O|numbers separated by comma.<br> For example **1,2** means Cases1 and Cases2 in [KSetStop.md](../doc/ide_test/IdeKmTestCase/4.KSetStop.md)|
|SpdmSession|string||O|numbers separated by comma.<br> For example **1,2** means Cases1 and Cases2 in [SpdmSession.md](../doc/ide_test/IdeKmTestCase/5.SpdmSession.md)|

### CXL-IDE Section settings
[Topology_x]
|Entry|Value|Default|Mandatory|Comment|
|------|------|------|------|------|
|type|string||M|must be **link_ide**|
|connection|string||M|available values are: **direct, switch**|
|segment|hex||M|The segment which rootport is connected to. For example 0x0000|
|bus|hex||M|The bus which rootport is connected to. For example 0x1a|
|path1|string||M|rootport_x to endpoint_y. Each ports are separated by ‘,’. For example: rootport_1,switch_1:port_1-port_2,endpoint_2|
|path2|string||O|rootport_x to endpoint_y. Each ports are separated by ‘,’. For example: rootport_1,switch_1:port_1-port_3,endpoint_3. <br/>**Note: path2 is only available in the connection of peer2peer**|
|stream_id|number|0|O|it shall always be **0**. Decimal (0) or hex with the 0x prefix (0x0) is accepted|

[Configration_x]
|Entry|Value|Default|Mandatory|Comment|
|------|------|------|------|------|
|type|string||M|must be **link_ide**|
|category|string||M|must be **cxl-ide**|
|cxl_ide_mode|string|containment|O|available values are **containment** or **skid**|
|default|0/1|1|O||
|pcrc_disable|0/1|0|O||
|ide_stop|0/1|0|O||
|cxl_get_key|0/1|0|O|Generate keys by IDEKM GET_KEY when setting up CXL.memcache IDE Stream.|

[TestSuite_x]
|Entry|Value|Default|Mandatory|Comment|
|------|------|------|------|------|
|type|string||M|must be **link_ide**|
|category|string||M|must be **cxl-ide**|
|topology|number||M|Topology_x|
|configuration|number||M|Configuration_x|
|query|string||O|numbers separated by comma.<br> For example **1,2** means Cases1 and Cases2 in [CxlQuery.md](../doc/cxl_ide_test/CxlIdeKmTestCase/1.CxlQuery.md)|
|KeyProg|string||O|numbers separated by comma.<br> For example **1,2** means Cases1 and Cases2 in [CxlKeyProg.md](../doc/cxl_ide_test/CxlIdeKmTestCase/2.CxlKeyProg.md)|
|KSetGo|string||O|numbers separated by comma.<br> For example **1** means Cases1 in [CxlKSetGo.md](../doc/cxl_ide_test/CxlIdeKmTestCase/3.CxlKSetGo.md)|
|KSetStop|string||O|numbers separated by comma.<br> For example **1** means Cases1 in [CxlKSetStop.md](../doc/cxl_ide_test/CxlIdeKmTestCase/4.CxlKSetStop.md)|
|GetKey|string||O|numbers separated by comma.<br> For example **1** means Cases1 in [CxlGetKey.md](../doc/cxl_ide_test/CxlIdeKmTestCase/5.CxlGetKey.md)|

### CXL-TSP Section settings
[Topology_x]
|Entry|Value|Default|Mandatory|Comment|
|------|------|------|------|------|
|type|string||M|must be **link_ide**|
|connection|string||M|available values are: **direct, switch**|
|segment|hex||M|The segment which rootport is connected to. For example 0x0000|
|bus|hex||M|The bus which rootport is connected to. For example 0x1a|
|path1|string||M|rootport_x to endpoint_y. Each ports are separated by ‘,’. For example: rootport_1,switch_1:port_1-port_2,endpoint_2|
|path2|string||O|rootport_x to endpoint_y. Each ports are separated by ‘,’. For example: rootport_1,switch_1:port_1-port_3,endpoint_3. <br/>**Note: path2 is only available in the connection of peer2peer**|
|stream_id|number|0|O|it shall always be **0**. Decimal (0) or hex with the 0x prefix (0x0) is accepted|

[Configration_x]
|Entry|Value|Default|Mandatory|Comment|
|------|------|------|------|------|
|type|string||M|must be **link_ide**|
|category|string||M|must be **cxl-tsp**|
|default|0/1|1|O||

[TestSuite_x]
|Entry|Value|Default|Mandatory|Comment|
|------|------|------|------|------|
|type|string||M|must be **link_ide**|
|category|string||M|must be **cxl-tsp**|
|topology|number||M|Topology_x|
|configuration|number||M|Configuration_x|
|GetVersion|string||O|numbers separated by comma.<br> For example **1** means Case1 in [GetTargetTspVersionResponse.md](../doc/tsp_test/TspTestCase/1.GetTargetTspVersionResponse.md)|
|GetCaps|string||O|numbers separated by comma.<br> For example **1** means Case1 in [GetTargetTspCapabilitiesResponse.md](../doc/tsp_test/TspTestCase/2.GetTargetTspCapabilitiesResponse.md)|
|SetConfiguration|string||O|numbers separated by comma.<br> For example **1** means Case1 in [SetTargetTspConfigurationResponse.md](../doc/tsp_test/TspTestCase/3.SetTargetTspConfigurationResponse.md)|
|GetConfiguration|string||O|numbers separated by comma.<br> For example **1** means Case1 in [GetTargetTspConfigurationResponse.md](../doc/tsp_test/TspTestCase/4.GetTargetTspConfigurationResponse.md)|
|GetConfigurationReport|string||O|numbers separated by comma.<br> For example **1** means Case1 in [GetTargetTspConfigurationReportResponse.md](../doc/tsp_test/TspTestCase/5.GetTargetTspConfigurationReportResponse.md)|
|LockConfiguration|string||O|numbers separated by comma.<br> For example **1,2** means Case1 and Case2 in [LockTargetTspConfigurationResponse.md](../doc/tsp_test/TspTestCase/6.LockTargetTspConfigurationResponse.md)|

### SPDM Section settings
[Topology_x]
|Entry|Value|Default|Mandatory|Comment|
|------|------|------|------|------|
|type|string||M|must be **link_ide**. A peer2peer topology must be **selective_ide**|
|connection|string||M|available values are: **direct, switch, peer2peer**. peer2peer requires type **selective_ide**|
|segment|hex||M|The segment which rootport is connected to. For example 0x0000|
|bus|hex||M|The bus which rootport is connected to. For example 0x1a|
|path1|string||M|rootport_x to endpoint_y. Each ports are separated by ‘,’. For example: rootport_1,switch_1:port_1-port_2,endpoint_2. <br/>In peer2peer it ends at the stream partner. See [Peer to peer topology](#peer-to-peer-topology)|
|path2|string||O|rootport_x to endpoint_y. Each ports are separated by ‘,’. For example: rootport_1,switch_1:port_1-port_3,endpoint_3. <br/>**Note: path2 is mandatory in the connection of peer2peer and invalid in the other connections. It ends at the device under test**|

[Configration_x]
|Entry|Value|Default|Mandatory|Comment|
|------|------|------|------|------|
|category|string|spdm|M|must be **spdm**|

[TestSuite_x]
|Entry|Value|Default|Mandatory|Comment|
|------|------|------|------|------|
|category|string|spdm|M|must be **spdm**|
|topology|number||M|Topology_x|
|configuration|number||M|Configuration_x|
|Version|string||O|numbers separated by comma.<br> For example **1** means Cases1 in [Version.md](https://github.com/DMTF/SPDM-Responder-Validator/blob/main/doc/1.Version.md)|
|Capabilities|string||O|numbers separated by comma.<br> For example **1,2** means Cases1 and Cases2 in [Capabilities.md](https://github.com/DMTF/SPDM-Responder-Validator/blob/main/doc/2.Capabilities.md)|
|Algorithms|string||O|numbers separated by comma.<br> For example **1,2** means Cases1 and Cases2 in [Algorithms.md](https://github.com/DMTF/SPDM-Responder-Validator/blob/main/doc/3.Algorithms.md)|
|Certificate|string||O|numbers separated by comma.<br> For example **1,2** means Cases1 and Cases2 in [Certificate.md](https://github.com/DMTF/SPDM-Responder-Validator/blob/main/doc/5.Certificate.md)|
|Measurements|string||O|numbers separated by comma.<br> For example **1,2** means Cases1 and Cases2 in [Measurements.md](https://github.com/DMTF/SPDM-Responder-Validator/blob/main/doc/7.Measurements.md)|
|KeyExchangeRsp|string||O|numbers separated by comma.<br> For example **1,2** means Cases1 and Cases2 in [KeyExchangeRsp.md](https://github.com/DMTF/SPDM-Responder-Validator/blob/main/doc/8.KeyExchangeRsp.md)|
|FinishRsp|string||O|numbers separated by comma.<br> For example **1,2** means Cases1 and Cases2 in [FinishRsp.md](https://github.com/DMTF/SPDM-Responder-Validator/blob/main/doc/9.FinishRsp.md)|
|EndSessionAck|string||O|numbers separated by comma.<br> For example **1,2** means Cases1 and Cases2 in [EndSessionAck.md](https://github.com/DMTF/SPDM-Responder-Validator/blob/main/doc/16.EndSessionAck.md)|

### TDISP Section settings
[Topology_x]
|Entry|Value|Default|Mandatory|Comment|
|------|------|------|------|------|
|type|string||M|available values are: **selective_ide, link_ide, selective_and_link_ide**|
|connection|string||M|available values are: **direct, switch, peer2peer**. peer2peer requires type **selective_ide**|
|segment|hex||M|The segment which rootport is connected to. For example 0x0000|
|bus|hex||M|The bus which rootport is connected to. For example 0x1a|
|tdisp_function_id|hex|0x0|O|FUNCTION_ID of the device hosting the TDI. Refer to PCIE/TDISP spec for more detailed information|
|path1|string||M|rootport_x to endpoint_y. Each ports are separated by ‘,’. For example: rootport_1,switch_1:port_1-port_2,endpoint_2. <br/>In peer2peer it ends at the stream partner. See [Peer to peer topology](#peer-to-peer-topology)|
|path2|string||O|rootport_x to endpoint_y. Each ports are separated by ‘,’. For example: rootport_1,switch_1:port_1-port_3,endpoint_3. <br/>**Note: path2 is mandatory in the connection of peer2peer and invalid in the other connections. It ends at the device under test**|
|stream_id|number|0|O|it shall be in [0, 255]. Decimal (for example 16) or hex with the 0x prefix (for example 0x10) is accepted. It is the StreamID of the Selective IDE stream and the default_stream_id of LOCK_INTERFACE_REQUEST (default_Selective_IDE_Stream_ID in the TDISP test cases)|

[Configration_x]
|Entry|Value|Default|Mandatory|Comment|
|------|------|------|------|------|
|type|string||M|available values are **selective_ide, link_ide, selective_and_link_ide**|
|category|string|tdisp|M|must be **tdisp**|

[TestSuite_x]
|Entry|Value|Default|Mandatory|Comment|
|------|------|------|------|------|
|type|string||M|available values are: **selective_ide, link_ide, selective_and_link_ide**|
|category|string|tdisp|M|must be **tdisp**|
|topology|number||M|Topology_x|
|configuration|number||M|Configuration_x|
|Version|string||O|numbers separated by comma.<br> For example **1** means Cases1 in [TdispVersion.md](../doc/tdisp_test/TdispTestCase/1.TdispVersion.md)|
|Capabilities|string||O|numbers separated by comma.<br> For example **1** means Cases1 in [TdispCapabilities.md](../doc/tdisp_test/TdispTestCase/2.TdispCapabilities.md)|
|LockInterface|string||O|numbers separated by comma.<br> For example **1,2** means Cases1 and Cases2 in [LockInterfaceResponse.md](../doc/tdisp_test/TdispTestCase/3.LockInterfaceResponse.md)|
|DeviceReport|string||O|numbers separated by comma.<br> For example **1,2** means Cases1 and Cases2 in [DeviceInterfaceReport.md](../doc/tdisp_test/TdispTestCase/4.DeviceInterfaceReport.md)|
|DeviceState|string||O|numbers separated by comma.<br> For example **1,2** means Cases1 and Cases2 in [DeviceInterfaceState.md](../doc/tdisp_test/TdispTestCase/5.DeviceInterfaceState.md)|
|StartInterface|string||O|numbers separated by comma.<br> For example **1,2** means Cases1 and Cases2 in [StartInterfaceResponse.md](../doc/tdisp_test/TdispTestCase/6.StartInterfaceResponse.md)|
|StopInterface|string||O|numbers separated by comma.<br> For example **1,2** means Cases1 and Cases2 in [StopInterfaceResponse.md](../doc/tdisp_test/TdispTestCase/7.StopInterfaceResponse.md)|

### MULTI-IDE Section settings
MULTI-IDE sets up and tears down several IDE streams within one SPDM session.
It is for devices which support only one SPDM session but more than one IDE stream.
Both the rootport and the device shall have the PCIE IDE Extended Capability.

[Topology_x]
|Entry|Value|Default|Mandatory|Comment|
|------|------|------|------|------|
|type|string||M|must be **selective_and_link_ide**|
|connection|string||M|must be **direct**|
|segment|hex||M|The segment which rootport is connected to. For example 0x0000|
|bus|hex||M|The bus which rootport is connected to. For example 0x1a|
|path1|string||M|rootport_x to endpoint_y. For example: rootport_1,endpoint_1|
|streams|string||M|IDE streams separated by ','. Each stream is **type:stream_id[:tc=N][:addr=base-limit]**. For example **link_ide:1,selective_ide:2,cxl_cm_ide:0**. See below.|

```streams```:
- Available types are **link_ide** (PCIE/CXL.io Link IDE), **selective_ide** (PCIE/CXL.io Selective IDE) and **cxl_cm_ide** (CXL.cachemem IDE).
- 1 to 17 streams: at most 8 link_ide, at most 8 selective_ide and at most 1 cxl_cm_ide.
  The rootport and the device shall also have enough free Link/Selective IDE Stream Register Blocks, and the rootport enough free stream_x and key/iv slots. This is checked when the test group is set up.
- stream_id shall be in [0, 255]. stream_ids of link_ide and selective_ide streams shall be different. stream_id of cxl_cm_ide shall be **0**.
- Optional attributes of link_ide and selective_ide streams, separated by ':':
  - **tc=N**: Traffic Class of the stream, N in [0, 7]. Default 0.
  - **addr=base-limit** (selective_ide only): memory range in hex that the stream covers on the rootport, for example **addr=0x80000000-0x801fffff**. base shall be 1MB aligned and limit shall end with fffff. The range shall be inside the device memory window. Default is the whole device memory window. The device side always covers all addresses.
- cxl_cm_ide accepts no attributes.
- link_ide streams shall use different TCs: a Link IDE Stream secures all TLPs of its TC (PCIe 6.2 Section 6.33).
- selective_ide streams shall use different TCs: Selective IDE Streams with the same TC shall not overlap in RID and address range (PCIe 6.2 Section 6.33.4), and in a direct topology they all target the same device. A link_ide and a selective_ide stream may use the same TC.
- The streams are set up in the order of the list and torn down in the same order.
- ```stream_id``` entry is not used.
- teeio-validator does not generate traffic. A stream with tc=N only sees traffic with TC N, and a selective_ide stream with addr only sees requests to that range. See [run_traffic.md](run_traffic.md).

[Configration_x]
|Entry|Value|Default|Mandatory|Comment|
|------|------|------|------|------|
|category|string||M|must be **multi-ide**|
|cxl_ide_mode|string|containment|O|available values are **containment** or **skid**. It is used by the cxl_cm_ide stream.|
|default|0/1|1|O||

[TestSuite_x]
|Entry|Value|Default|Mandatory|Comment|
|------|------|------|------|------|
|category|string||M|must be **multi-ide**|
|topology|number||M|Topology_x|
|configuration|number||M|Configuration_x|
|MultiStream|string||O|numbers separated by comma.<br> For example **1,2** means Case1 and Case2 in [MultiStream.md](../doc/multi_ide_test/MultiIdeTestCase/1.MultiStream.md)|

### Peer to peer topology
In a peer to peer topology (**connection = peer2peer**) two endpoints below the same switch use one Selective IDE stream.
The traffic does not go through the rootport, and the rootport is not an end of the stream.
See [Config 1.3 (peer to peer)](../doc/ide_test/IdeKmTestTopology/1.SelectiveIDE.md#config-13-peer-to-peer).

- peer2peer is available in the categories **pcie-ide**, **tdisp** and **spdm**. **cxl-ide**, **cxl-tsp** and **multi-ide** reject it.
- type shall be **selective_ide**. A Link IDE stream ends at the next port, so it cannot go through a switch.
- path1 and path2 are mandatory. Both start at the same rootport and go through the same switch upstream port. Each one ends at a different endpoint.
- The endpoint of **path2** is the device under test (DUT). The test cases check this device.
- The endpoint of **path1** is the stream partner. It takes the place of the rootport: teeio-validator opens an SPDM session with it and programs its keys with IDE_KM.
- The rootport is only used to scan the buses. Its IDE registers and keys are not changed.
- To test the other endpoint as the DUT, swap path1 and path2.
- Both endpoints shall support Selective IDE, DOE and IDE_KM. The switch ports shall support Flow-Through IDE Streams.
- SPDM tests talk to the DUT only.
- PCIE-IDE configurations: **selective_ide_for_configuration** is not supported, because only the Root Complex sends Configuration Requests. **flit_mode_disable** is set in the switch downstream ports above both endpoints.

For example, endpoint_1 is the stream partner and endpoint_2 is the DUT:
```
[Topology_4]
type            = selective_ide
connection      = peer2peer
bus             = 0x1a
path1           = rootport_1,switch_1:port_1-port_2,endpoint_1
path2           = rootport_1,switch_1:port_1-port_3,endpoint_2
stream_id       = 4
```
