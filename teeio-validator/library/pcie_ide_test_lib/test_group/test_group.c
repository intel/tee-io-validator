/**
 *  Copyright Notice:
 *  Copyright 2023-2024 Intel. All rights reserved.
 *  License: BSD 3-Clause License.
 **/

#include <stdlib.h>
#include <stdio.h>
#include <ctype.h>
#include <string.h>
#include <unistd.h>

#include "hal/base.h"
#include "hal/library/debuglib.h"

#include "library/spdm_requester_lib.h"
#include "library/spdm_crypt_lib.h"
#include "ide_test.h"
#include "helperlib.h"
#include "teeio_debug.h"
#include "pcie_ide_lib.h"
#include "pcie_ide_test_lib.h"
#include "teeio_spdmlib.h"
#include "library/pci_ide_km_common_lib.h"
#include "library/pci_ide_km_requester_lib.h"

bool scan_devices(void *test_context)
{
  bool ret = false;
  pcie_ide_test_group_context_t *context = (pcie_ide_test_group_context_t *)test_context;
  TEEIO_ASSERT(context->common.signature == GROUP_CONTEXT_SIGNATURE);

  IDE_TEST_TOPOLOGY *top = context->common.top;

  // first scan pcie devices to populate the complete bdf of each devices in a specific topology
  if(top->connection == IDE_TEST_CONNECT_DIRECT || top->connection == IDE_TEST_CONNECT_SWITCH) {
    // root_port and upper_port is the same port
    ret = scan_devices_at_bus(context->common.root_port.port, context->common.lower_port.port, context->common.sw_conn1, context->common.top->segment, context->common.top->bus);
    if(ret) {
      context->common.upper_port.port->bus = context->common.root_port.port->bus;
      strncpy(context->common.upper_port.port->bdf, context->common.root_port.port->bdf, BDF_LENGTH);
    }
  } else if(top->connection == IDE_TEST_CONNECT_P2P) {
    // root_port and upper_port is not the same port
    ret = scan_devices_at_bus(context->common.root_port.port, context->common.upper_port.port, context->common.sw_conn1, context->common.top->segment, context->common.top->bus);
    if(ret) {
      ret = scan_devices_at_bus(context->common.root_port.port, context->common.lower_port.port, context->common.sw_conn2, context->common.top->segment, context->common.top->bus);
    }
  }

  return ret;
}

// IDE_KM QUERY_RESP Segment is 0 for non-Root Ports (PCIe 6.2 sec 6.33.3)
static bool ide_query_segment_match(uint8_t port_index, uint8_t segment, uint8_t target_segment)
{
  if (segment == 0 && target_segment != 0) {
    TEEIO_DEBUG((TEEIO_DEBUG_WARN, "Port %d reports segment=0x%x, expected segment=0x%x. Skip segment check.\n",
                 port_index, segment, target_segment));
    return true;
  }

  return segment == target_segment;
}

// use ide_km to query the port_index matching with BDF of lower port
bool ide_query_port_index(void *test_context)
{
  pcie_ide_test_group_context_t *context = (pcie_ide_test_group_context_t *)test_context;

  return pcie_ide_query_port_index(&context->spdm_doe, context->common.lower_port.port,
                                   &context->common.lower_port.port->port_index);
}

// use ide_km to query the port_index matching with BDF of dev_port
bool pcie_ide_query_port_index(spdm_doe_context_t *spdm_doe, IDE_PORT *dev_port, uint8_t *matched_port_index)
{
  libspdm_return_t status;
  uint8_t port_index = 0;
  uint8_t dev_func = ((dev_port->device & 0x1f) << 3) | (dev_port->function & 0x7);
  uint8_t bus = dev_port->bus;
  uint8_t segment = dev_port->segment;
  uint8_t max_port_index = 0;
  uint32_t ide_reg_block[PCI_IDE_KM_IDE_REG_BLOCK_SUPPORTED_COUNT] = {0};
  uint32_t ide_reg_block_count = PCI_IDE_KM_IDE_REG_BLOCK_SUPPORTED_COUNT;
  uint8_t target_dev_func = dev_func;
  uint8_t target_bus = bus;
  uint8_t target_segment = segment;
  bool found = false;

  TEEIO_DEBUG((TEEIO_DEBUG_INFO, "Querying PCI IDE KM for dev_func=0x%x, bus=0x%x, segment=0x%x\n",
               target_dev_func, target_bus, target_segment));
  status = pci_ide_km_query(spdm_doe->doe_context,
                            spdm_doe->spdm_context,
                            &spdm_doe->session_id,
                            port_index, &dev_func, &bus,
                            &segment, &max_port_index,
                            ide_reg_block, &ide_reg_block_count);
  if (LIBSPDM_STATUS_IS_ERROR(status)) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "pci_ide_km_query failed with status=0x%x\n", status));
    return false;
  }
  TEEIO_DEBUG((TEEIO_DEBUG_VERBOSE, "pci_ide_km_query result: port_index=%d dev_func=0x%x bus=0x%x segment=0x%x max_port_index=%d\n",
               port_index, dev_func, bus, segment, max_port_index));

  if (target_dev_func == dev_func && target_bus == bus && ide_query_segment_match(port_index, segment, target_segment)) {
    *matched_port_index = port_index;
    TEEIO_DEBUG((TEEIO_DEBUG_INFO, "Found matching port_index=%d for lower_port\n", port_index));
    found = true;
  } else if (max_port_index > 0) {
    for (port_index = 1; port_index < max_port_index + 1; port_index++) {
      status = pci_ide_km_query(spdm_doe->doe_context,
                                spdm_doe->spdm_context,
                                &spdm_doe->session_id,
                                port_index, &dev_func, &bus,
                                &segment, &max_port_index,
                                ide_reg_block, &ide_reg_block_count);
      if (LIBSPDM_STATUS_IS_ERROR(status)) {
        TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "pci_ide_km_query failed with status=0x%x\n", status));
        return false;
      }
      TEEIO_DEBUG((TEEIO_DEBUG_VERBOSE, "pci_ide_km_query result: port_index=%d dev_func=0x%x bus=0x%x segment=0x%x max_port_index=%d\n",
                  port_index, dev_func, bus, segment, max_port_index));

      if (target_dev_func == dev_func && target_bus == bus && ide_query_segment_match(port_index, segment, target_segment)) {
        *matched_port_index = port_index;
        TEEIO_DEBUG((TEEIO_DEBUG_INFO, "Found matching port_index=%d for lower_port\n", port_index));
        found = true;
      }
    }
  }

  return found;
}

// open an SPDM session with the endpoint at port_context and query its IDE_KM port_index
static bool pcie_ide_connect_endpoint(ide_common_test_port_context_t *port_context, spdm_doe_context_t *spdm_doe, uint8_t *port_index)
{
  TEEIO_DEBUG((TEEIO_DEBUG_INFO, "Connect SPDM to %s(%s)\n", port_context->port->port_name, port_context->port->bdf));

  spdm_doe->session_id = 0;
  spdm_doe->spdm_context = spdm_client_init_with_doe(port_context->cfg_space_fd, port_context->doe_offset);
  if(spdm_doe->spdm_context == NULL) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "spdm_client_init failed for %s.\n", port_context->port->port_name));
    return false;
  }

  if(!spdm_connect(spdm_doe->spdm_context, &spdm_doe->session_id)) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "spdm_connect failed for %s.\n", port_context->port->port_name));
    goto ConnectEndpointFail;
  }

  if(!pcie_ide_query_port_index(spdm_doe, port_context->port, port_index)) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "Query port_index failed for %s.\n", port_context->port->port_name));
    goto ConnectEndpointFail;
  }

  return true;

ConnectEndpointFail:
  teeio_spdm_session_close(&spdm_doe->spdm_context, &spdm_doe->session_id);
  return false;
}

static void pcie_ide_close_port_fd(ide_common_test_port_context_t *port_context)
{
  if(port_context->cfg_space_fd > 0) {
    close(port_context->cfg_space_fd);
    unset_device_info(port_context->cfg_space_fd);
  }
  port_context->cfg_space_fd = 0;
}

bool pcie_ide_p2p_open(pcie_ide_test_group_context_t *context)
{
  ide_common_test_port_context_t *upper_port = &context->common.upper_port;
  ide_common_test_port_context_t *lower_port = &context->common.lower_port;

  TEEIO_ASSERT(context->common.top->connection == IDE_TEST_CONNECT_P2P);

  if(!init_dev_port(context)) {
    lower_port->cfg_space_fd = 0;
    return false;
  }

  if(!init_p2p_partner_port(context)) {
    goto P2POpenFail;
  }

  // Connect the partner first: spdm_connect writes the certificates and measurements
  // of the device to files, so the files are the ones of the DUT at the end.
  if(!pcie_ide_connect_endpoint(upper_port, &context->partner_spdm_doe, &context->partner_port_index)) {
    goto P2POpenFail;
  }

  if(!pcie_ide_connect_endpoint(lower_port, &context->spdm_doe, &lower_port->port->port_index)) {
    teeio_spdm_session_close(&context->partner_spdm_doe.spdm_context, &context->partner_spdm_doe.session_id);
    goto P2POpenFail;
  }

  TEEIO_DEBUG((TEEIO_DEBUG_INFO, "peer2peer: DUT %s port_index=%d, partner %s port_index=%d\n",
              lower_port->port->port_name, lower_port->port->port_index,
              upper_port->port->port_name, context->partner_port_index));

  return true;

P2POpenFail:
  pcie_ide_close_port_fd(upper_port);
  pcie_ide_close_port_fd(lower_port);
  return false;
}

void pcie_ide_p2p_close(pcie_ide_test_group_context_t *context)
{
  IDE_TEST_TOPOLOGY *top = context->common.top;

  TEEIO_ASSERT(top->connection == IDE_TEST_CONNECT_P2P);

  teeio_spdm_session_close(&context->spdm_doe.spdm_context, &context->spdm_doe.session_id);
  teeio_spdm_session_close(&context->partner_spdm_doe.spdm_context, &context->partner_spdm_doe.session_id);

  // clear the stream registers in both endpoints. The rootport is not touched.
  close_dev_port(&context->common.lower_port, top->type);
  close_dev_port(&context->common.upper_port, top->type);
}

// selective_ide test group

/**
 * This function works to setup selective_ide and link_ide
 *
 * 1. open cofiguration_space and find the ecap_offset
 * 2. map kcbar to user space
 * 3. initialize spdm_context and doe_context
 * 4. setup spdm_session
 */
static bool common_test_group_setup(void *test_context)
{
  bool ret = false;

  pcie_ide_test_group_context_t *context = (pcie_ide_test_group_context_t *)test_context;
  TEEIO_ASSERT(context->common.signature == GROUP_CONTEXT_SIGNATURE);

  // first scan devices
  if(!scan_devices(test_context)) {
    teeio_record_group_result(TEEIO_TEST_GROUP_FUNC_SETUP, TEEIO_TEST_RESULT_FAILED, "Scan device failed.");
    return false;
  }

  IDE_TEST_TOPOLOGY *top = context->common.top;
  if(top->connection == IDE_TEST_CONNECT_P2P) {
    // the partner endpoint (upper_port) replaces the root port
    if(!pcie_ide_p2p_open(context)) {
      teeio_record_group_result(TEEIO_TEST_GROUP_FUNC_SETUP, TEEIO_TEST_RESULT_FAILED, "Initialize peer2peer endpoints failed.");
      return false;
    }
    teeio_record_group_result(TEEIO_TEST_GROUP_FUNC_SETUP, TEEIO_TEST_RESULT_PASS, "");
    return true;
  }

  // initialize lower_port
  ret = init_dev_port(context);
  if(!ret) {
    teeio_record_group_result(TEEIO_TEST_GROUP_FUNC_SETUP, TEEIO_TEST_RESULT_FAILED, "Initialize device port failed.");
    return false;
  }

  if(top->connection == IDE_TEST_CONNECT_DIRECT || top->connection == IDE_TEST_CONNECT_SWITCH) {
    ret = init_root_port(context);
  } else {
    ret = false;
  }

  if (!ret) {
    teeio_record_group_result(TEEIO_TEST_GROUP_FUNC_SETUP, TEEIO_TEST_RESULT_FAILED, "Initialize root port failed.");
    return false;
  }

  // init spdm_context
  void *spdm_context = spdm_client_init();
  if(spdm_context == NULL) {
    teeio_record_group_result(TEEIO_TEST_GROUP_FUNC_SETUP, TEEIO_TEST_RESULT_FAILED, "Initialize spdm failed.");
    return false;
  }

  uint32_t session_id = 0;
  if(!spdm_connect(spdm_context, &session_id)) {
    teeio_record_group_result(TEEIO_TEST_GROUP_FUNC_SETUP, TEEIO_TEST_RESULT_FAILED, "Spdm connect failed.");
    return false;
  }

  context->spdm_doe.spdm_context = spdm_context;
  context->spdm_doe.session_id = session_id;

  if (!ide_query_port_index(test_context)) {
    teeio_record_group_result(TEEIO_TEST_GROUP_FUNC_SETUP, TEEIO_TEST_RESULT_FAILED, "Query port_index for lower_port failed.");
    return false;
  }

  teeio_record_group_result(TEEIO_TEST_GROUP_FUNC_SETUP, TEEIO_TEST_RESULT_PASS, "");

  return true;
}

static bool common_test_group_teardown(void *test_context)
{
  pcie_ide_test_group_context_t *context = (pcie_ide_test_group_context_t *)test_context;
  TEEIO_ASSERT(context->common.signature == GROUP_CONTEXT_SIGNATURE);

  IDE_TEST_TOPOLOGY *top = context->common.top;
  if(top->connection == IDE_TEST_CONNECT_P2P) {
    pcie_ide_p2p_close(context);
    teeio_record_group_result(TEEIO_TEST_GROUP_FUNC_TEARDOWN, TEEIO_TEST_RESULT_PASS, "");
    return true;
  }

  // close spdm_session and free spdm_context
  if(context->spdm_doe.spdm_context != NULL) {
    spdm_stop(context->spdm_doe.spdm_context, context->spdm_doe.session_id);
    free(context->spdm_doe.spdm_context);
    context->spdm_doe.spdm_context = NULL;
    context->spdm_doe.session_id = 0;
  }

  // close ports
  close_dev_port(&context->common.lower_port, top->type);

  if(top->connection == IDE_TEST_CONNECT_DIRECT || top->connection == IDE_TEST_CONNECT_SWITCH) {
    close_root_port(context);
  }

  teeio_record_group_result(TEEIO_TEST_GROUP_FUNC_TEARDOWN, TEEIO_TEST_RESULT_PASS, "");

  return true;
}

bool pcie_ide_test_group_setup_sel(void *test_context)
{
  return common_test_group_setup(test_context);
}

bool pcie_ide_test_group_teardown_sel(void *test_context)
{
  return common_test_group_teardown(test_context);
}

// link_ide test group
bool pcie_ide_test_group_setup_link(void *test_context)
{
  return common_test_group_setup(test_context);
}

bool pcie_ide_test_group_teardown_link(void *test_context)
{
  return common_test_group_teardown(test_context);
}

// selective_and_link_ide test group
bool pcie_ide_test_group_setup_sel_link(void *test_context)
{
  NOT_IMPLEMENTED("selective_and_link_ide topology");
  return true;
}

bool pcie_ide_test_group_teardown_sel_link(void *test_context)
{
  NOT_IMPLEMENTED("selective_and_link_ide topology");
  return true;
}