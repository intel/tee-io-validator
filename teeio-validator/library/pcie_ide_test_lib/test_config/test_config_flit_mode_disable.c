/**
 *  Copyright Notice:
 *  Copyright 2025 Intel. All rights reserved.
 *  License: BSD 3-Clause License.
 **/

#include <stdlib.h>
#include <ctype.h>

#include "hal/base.h"
#include "hal/library/debuglib.h"

#include "ide_test.h"
#include "helperlib.h"
#include "teeio_debug.h"
#include "pcie_ide_lib.h"
#include "pcie_ide_test_lib.h"

// Check if disabling PCIE Flit Mode is supported on the given port context
bool check_flit_mode_disable_supported(ide_common_test_port_context_t *port_context, bool is_upper_port)
{
  if (!pcie_check_flit_mode_enabled(port_context)) {
    TEEIO_DEBUG((TEEIO_DEBUG_INFO, "Flit Mode is not enabled.\n"));
    return false;
  }

  // Downstream Port should support dll active reporting for link down/up operation
  if (is_upper_port) {
    int fd = port_context->cfg_space_fd;
    PCIE_LINK_CAP upper_link_cap;

    uint32_t pcie_cap_offset = get_cap_offset(fd, PCIE_CAPABILITY_ID);
    uint32_t offset;

    offset = pcie_cap_offset + PCIE_LINK_CAP_OFFSET;
    upper_link_cap.raw = device_pci_read_32(offset, fd);
    TEEIO_DEBUG((TEEIO_DEBUG_INFO, "Upper Port Link Cap: 0x%08x\n", upper_link_cap.raw));
    if (upper_link_cap.dll_active_reporting) {
      TEEIO_DEBUG((TEEIO_DEBUG_INFO, "Upper Port DLL Active Reporting Supported\n"));
      return true;
    } else {
      TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "Upper Port DLL Active Reporting Not Supported\n"));
      return false;
    }
  }

  return true;
}

bool test_config_flit_mode_disable_support_common(void *test_context)
{
  ide_common_test_config_context_t *config_context = (ide_common_test_config_context_t *)test_context;
  TEEIO_ASSERT(config_context->signature == CONFIG_CONTEXT_SIGNATURE);

  pcie_ide_test_group_context_t *group_context = config_context->group_context;
  TEEIO_ASSERT(group_context->common.signature == GROUP_CONTEXT_SIGNATURE);

  bool result = true;

  IDE_TEST_TOPOLOGY *top = group_context->common.top;
  if(top->connection == IDE_TEST_CONNECT_DIRECT || top->connection == IDE_TEST_CONNECT_SWITCH) {
    result = check_flit_mode_disable_supported(&group_context->common.upper_port, true);
    if (!result) {
      TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "Flit mode not enabled on upper port.\n"));
      teeio_record_config_item_result(IDE_TEST_CONFIGURATION_TYPE_FLIT_MODE_DISABLE,
                                      TEEIO_TEST_CONFIG_FUNC_SUPPORT, TEEIO_TEST_RESULT_FAILED);
      return false;
    }

    result = check_flit_mode_disable_supported(&group_context->common.lower_port, false);
    if (!result) {
      TEEIO_DEBUG((TEEIO_DEBUG_WARN, "Flit mode not enabled on lower port.\n"));
      TEEIO_DEBUG((TEEIO_DEBUG_WARN, "Some device does not implement pcie link status2 register properly\n"));
      TEEIO_DEBUG((TEEIO_DEBUG_WARN, "Using upper port status as exam indicator\n"));
    }
  } else if (top->connection == IDE_TEST_CONNECT_P2P ){
    NOT_IMPLEMENTED("Open both root_port and upper_port for peer2peer connection.");
  } else {
    return false; // unsupported connection type
  }

  teeio_record_config_item_result(IDE_TEST_CONFIGURATION_TYPE_FLIT_MODE_DISABLE,
                                  TEEIO_TEST_CONFIG_FUNC_SUPPORT, TEEIO_TEST_RESULT_PASS);
  return true;
}

// PCIe Base Spec 6.2 Sec 6.6.1: for a Downstream Port that supports more than
// 5.0 GT/s, software polls Data Link Layer Link Active to know when Link
// training completes, and then waits a minimum of 100 ms before it sends a
// Configuration Request to the device below the Port. No fixed training time
// is given, so poll for up to 2 s (Linux polls for 1 s).
#define FLIT_MODE_LINK_POLL_INTERVAL_MS     10
#define FLIT_MODE_LINK_DOWN_TIMEOUT_MS      1000
#define FLIT_MODE_LINK_UP_TIMEOUT_MS        2000
#define FLIT_MODE_LINK_UP_CFG_DELAY_MS      100
// PCIe Base Spec 6.2 Sec 6.6.1: software must allow at least 1.0 s after a
// Conventional Reset before it decides that a device which does not complete
// a Configuration Request successfully is broken. The link down resets the
// device.
#define FLIT_MODE_DEVICE_READY_TIMEOUT_MS   1000
// Time for a write to Link Control to take effect
#define FLIT_MODE_LINK_CTRL_SETTLE_MS       10

// libspdm_sleep() takes microseconds
#define FLIT_MODE_MS_TO_US(ms)              ((ms) * 1000)

static bool wait_for_dll_link_active(int fd, uint32_t pcie_cap_offset, bool active, uint32_t timeout_ms)
{
  uint32_t offset = pcie_cap_offset + PCIE_LINK_STATUS_OFFSET;
  uint32_t waited_ms = 0;
  PCIE_LINK_STATUS pcie_link_status;

  pcie_link_status.raw = device_pci_read_16(offset, fd);
  TEEIO_DEBUG((TEEIO_DEBUG_INFO, "PCIE Link Status: 0x%04x. Waiting for DLL Link Active to be %d (timeout %d ms)...\n",
               pcie_link_status.raw, active, timeout_ms));
  while (pcie_link_status.data_link_layer_active != active && waited_ms < timeout_ms) {
    libspdm_sleep(FLIT_MODE_MS_TO_US(FLIT_MODE_LINK_POLL_INTERVAL_MS));
    waited_ms += FLIT_MODE_LINK_POLL_INTERVAL_MS;
    pcie_link_status.raw = device_pci_read_16(offset, fd);
  }

  if (pcie_link_status.data_link_layer_active != active) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "DLL Link Active is not %d after %d ms. PCIE Link Status: 0x%04x\n",
                 active, waited_ms, pcie_link_status.raw));
    return false;
  }

  TEEIO_DEBUG((TEEIO_DEBUG_INFO, "DLL Link Active is %d after %d ms. PCIE Link Status: 0x%04x\n",
               active, waited_ms, pcie_link_status.raw));
  return true;
}

static bool set_link_disable (ide_common_test_port_context_t *port_context, bool is_disable)
{
  int fd = port_context->cfg_space_fd;
  uint32_t pcie_cap_offset = get_cap_offset(fd, PCIE_CAPABILITY_ID);
  TEEIO_DEBUG((TEEIO_DEBUG_VERBOSE, "PCIE Capability Offset: 0x%02x\n", pcie_cap_offset));
  uint32_t offset;

  if (pcie_cap_offset == 0) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "%s: PCIE Capability is not found.\n", port_context->port->bdf));
    return false;
  }

  offset = pcie_cap_offset + PCIE_LINK_CTRL_OFFSET;
  PCIE_LINK_CTRL pcie_link_ctrl;
  pcie_link_ctrl.raw = device_pci_read_16(offset, fd);

  // set link disable
  pcie_link_ctrl.link_disable = is_disable; // Set Link Disable
  device_pci_write_16(offset, pcie_link_ctrl.raw, fd);
  libspdm_sleep(FLIT_MODE_MS_TO_US(FLIT_MODE_LINK_CTRL_SETTLE_MS));
  pcie_link_ctrl.raw = device_pci_read_16(offset, fd);
  TEEIO_DEBUG((TEEIO_DEBUG_INFO, "PCIE Link Control after set/clear Link Disable: 0x%04x\n", pcie_link_ctrl.raw));
  if (pcie_link_ctrl.link_disable != is_disable) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "Failed to set/clear Link Disable.\n"));
    return false;
  }

  if (!wait_for_dll_link_active(fd, pcie_cap_offset, !is_disable,
                                is_disable ? FLIT_MODE_LINK_DOWN_TIMEOUT_MS : FLIT_MODE_LINK_UP_TIMEOUT_MS)) {
    return false;
  }

  if (!is_disable) {
    libspdm_sleep(FLIT_MODE_MS_TO_US(FLIT_MODE_LINK_UP_CFG_DELAY_MS));
  }
  return true;
}

static bool wait_for_device_ready(ide_common_test_port_context_t *port_context)
{
  int fd = port_context->cfg_space_fd;
  uint32_t waited_ms = 0;
  uint16_t vendor_id = device_pci_read_16(PCIE_VENDOR_ID_OFFSET, fd);

  while (vendor_id == PCIE_CFG_NO_RESPONSE_16 && waited_ms < FLIT_MODE_DEVICE_READY_TIMEOUT_MS) {
    libspdm_sleep(FLIT_MODE_MS_TO_US(FLIT_MODE_LINK_POLL_INTERVAL_MS));
    waited_ms += FLIT_MODE_LINK_POLL_INTERVAL_MS;
    vendor_id = device_pci_read_16(PCIE_VENDOR_ID_OFFSET, fd);
  }

  if (vendor_id == PCIE_CFG_NO_RESPONSE_16) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "%s: device does not respond to Configuration Requests after %d ms.\n",
                 port_context->port->bdf, waited_ms));
    return false;
  }

  TEEIO_DEBUG((TEEIO_DEBUG_INFO, "%s: device is ready (Vendor ID 0x%04x).\n", port_context->port->bdf, vendor_id));
  return true;
}

static bool set_flit_mode_disable (ide_common_test_port_context_t *port_context, bool is_disable)
{
  int fd = port_context->cfg_space_fd;
  uint32_t pcie_cap_offset = get_cap_offset(fd, PCIE_CAPABILITY_ID);
  TEEIO_DEBUG((TEEIO_DEBUG_VERBOSE, "PCIE Capability Offset: 0x%02x\n", pcie_cap_offset));
  uint32_t offset;
  bool result;

  if (pcie_cap_offset == 0) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "%s: PCIE Capability is not found.\n", port_context->port->bdf));
    return false;
  }

  // set flit mode disable
  offset = pcie_cap_offset + PCIE_LINK_CTRL_OFFSET;
  PCIE_LINK_CTRL pcie_link_ctrl;
  pcie_link_ctrl.raw = device_pci_read_16(offset, fd);
  TEEIO_DEBUG((TEEIO_DEBUG_INFO, "PCIE Link Control: 0x%04x\n", pcie_link_ctrl.raw));

  pcie_link_ctrl.flit_mode_disable = is_disable;
  device_pci_write_16(offset, pcie_link_ctrl.raw, fd);
  libspdm_sleep(FLIT_MODE_MS_TO_US(FLIT_MODE_LINK_CTRL_SETTLE_MS));
  pcie_link_ctrl.raw = device_pci_read_16(offset, fd);
  TEEIO_DEBUG((TEEIO_DEBUG_INFO, "PCIE Link Control after %s Flit Mode Disable: 0x%04x\n", is_disable ? "set" : "clear", pcie_link_ctrl.raw));
  if (pcie_link_ctrl.flit_mode_disable != is_disable) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "Failed to %s Flit Mode Disable.\n", is_disable ? "set" : "clear"));
    return false;
  }

  result = set_link_disable(port_context, true);
  if (!result) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "Failed to disable link.\n"));
  }

  // Clear Link Disable also when the link did not go down.
  if (!set_link_disable(port_context, false)) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "Failed to enable link.\n"));
    return false;
  }

  if (!result) {
    return false;
  }

  // check flit_mode_status
  if (pcie_check_flit_mode_enabled(port_context) != is_disable) {
    TEEIO_DEBUG((TEEIO_DEBUG_INFO, "Flit Mode is %s.\n", is_disable ? "disabled" : "enabled"));
    return true;
  } else {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "Failed to %s Flit Mode.\n", is_disable ? "disable" : "enable"));
    return false;
  }
}

// Set (is_disable) or clear Flit Mode Disable in the upper port and retrain
// the link. Then wait until the device responds again and check the Flit Mode
// Status of both ports.
static bool set_link_flit_mode_disable(pcie_ide_test_group_context_t *group_context, bool is_disable)
{
  ide_common_test_port_context_t *upper_port = &group_context->common.upper_port;
  ide_common_test_port_context_t *lower_port = &group_context->common.lower_port;

  if (!set_flit_mode_disable(upper_port, is_disable)) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "Failed to %s Flit Mode on upper port.\n", is_disable ? "disable" : "enable"));
    return false;
  }

  if (!wait_for_device_ready(lower_port)) {
    return false;
  }

  if (pcie_check_flit_mode_enabled(lower_port) == is_disable) {
    TEEIO_DEBUG((TEEIO_DEBUG_WARN, "Flit Mode Status of lower port is not %s. Using upper port status as exam indicator.\n",
                 is_disable ? "disabled" : "enabled"));
  }

  return true;
}

bool test_config_flit_mode_disable_common (void *test_context, bool is_enable)
{
  ide_common_test_config_context_t *config_context = (ide_common_test_config_context_t *)test_context;
  TEEIO_ASSERT(config_context->signature == CONFIG_CONTEXT_SIGNATURE);

  pcie_ide_test_group_context_t *group_context = config_context->group_context;
  TEEIO_ASSERT(group_context->common.signature == GROUP_CONTEXT_SIGNATURE);

  teeio_test_config_func_t func = is_enable ? TEEIO_TEST_CONFIG_FUNC_ENABLE : TEEIO_TEST_CONFIG_FUNC_DISABLE;
  bool result;

  // Enabling this configuration disables Flit Mode. Disabling it restores
  // Flit Mode, which the support check requires to be enabled at the start.
  result = set_link_flit_mode_disable(group_context, is_enable);

  if (result) {
    // A link down resets the device, so program its IDE registers again.
    result = reset_ide_registers(&group_context->common.lower_port,
                                 group_context->common.top->type,
                                 group_context->stream_id,
                                 group_context->rp_stream_index,
                                 false);
    if (!result) {
      TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "Failed to reset IDE registers on lower port.\n"));
    }
  }

  if (!result && is_enable) {
    // The test case is skipped and the disable function is not called.
    // Restore Flit Mode here, so the following test cases can run.
    TEEIO_DEBUG((TEEIO_DEBUG_WARN, "Restore Flit Mode on the link.\n"));
    if (!set_link_flit_mode_disable(group_context, false)) {
      TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "Failed to restore Flit Mode. The link to the device may be down.\n"));
    }
  }

  teeio_record_config_item_result(IDE_TEST_CONFIGURATION_TYPE_FLIT_MODE_DISABLE, func,
                                  result ? TEEIO_TEST_RESULT_PASS : TEEIO_TEST_RESULT_FAILED);

  return result;
}

//  selective_ide flit mode disable test config
bool pcie_ide_test_config_flit_mode_disable_enable_sel(void *test_context)
{
  return test_config_flit_mode_disable_common(test_context, true);
}

bool pcie_ide_test_config_flit_mode_disable_disable_sel(void *test_context)
{
  return test_config_flit_mode_disable_common(test_context, false);
}

bool pcie_ide_test_config_flit_mode_disable_support_sel(void *test_context)
{
  return test_config_flit_mode_disable_support_common(test_context);
}

bool pcie_ide_test_config_flit_mode_disable_check_sel(void *test_context)
{
  return true;
}

//  link_ide flit mode disable test config
bool pcie_ide_test_config_flit_mode_disable_enable_link(void *test_context)
{
  return test_config_flit_mode_disable_common(test_context, true);
}

bool pcie_ide_test_config_flit_mode_disable_disable_link(void *test_context)
{
  return test_config_flit_mode_disable_common(test_context, false);
}


bool pcie_ide_test_config_flit_mode_disable_support_link(void *test_context)
{
  return test_config_flit_mode_disable_support_common(test_context);
}

bool pcie_ide_test_config_flit_mode_disable_check_link(void *test_context)
{
  return true;
}

// selective_and_link_ide flit mode disable test config
bool pcie_ide_test_config_flit_mode_disable_enable_sel_link(void *test_context)
{
  NOT_IMPLEMENTED("selective_and_link_ide topology");
  return false;
}

bool pcie_ide_test_config_flit_mode_disable_disable_sel_link(void *test_context)
{
  NOT_IMPLEMENTED("selective_and_link_ide topology");
  return false;
}

bool pcie_ide_test_config_flit_mode_disable_support_sel_link(void *test_context)
{
  NOT_IMPLEMENTED("selective_and_link_ide topology");
  return false;
}

bool pcie_ide_test_config_flit_mode_disable_check_sel_link(void *test_context)
{
  NOT_IMPLEMENTED("selective_and_link_ide topology");
  return false;
}
