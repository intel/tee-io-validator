/**
 *  Copyright Notice:
 *  Copyright 2023-2024 Intel. All rights reserved.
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

extern const char *m_ide_type_name[];
const char* m_config_name = "Selective IDE for Configuration Request";

bool set_sel_ide_for_cfg_req_in_ecap(
    int fd,
    TEST_IDE_TYPE ide_type,
    uint8_t ide_id,
    uint32_t ide_ecap_offset,
    bool enable
);

/**
 * Read back Selective IDE for Configuration Requests Enable (bit9) of the rootport.
*/
static bool test_config_is_sel_ide_for_cfg_req_set(ide_common_test_port_context_t* port_context,
                                                   TEST_IDE_TYPE ide_type)
{
  PCIE_SEL_IDE_STREAM_CTRL ide_stream_ctrl = {.raw = 0};
  ide_stream_ctrl.raw = read_ide_stream_ctrl_in_ecap(port_context->cfg_space_fd,
                          ide_type,
                          port_context->ide_id,
                          port_context->ecap_offset);

  TEEIO_DEBUG((TEEIO_DEBUG_INFO, "Read ide_stream_ctrl of rootport (%s) : 0x%08x\n",
              port_context->port ? port_context->port->bdf : "n/a", ide_stream_ctrl.raw));

  return ide_stream_ctrl.cfg_sel_ide == 1;
}

/**
 * Enable/Disable Selective_IDE for Configuration
 *
 * Selective IDE for Configuration Requests Enable is defined for Root Ports
 * only. For other ports the bit is RsvdP (PCIe Base 6.2, 7.9.26.5.2), so it is
 * not written on the lower port. The lower port behavior depends only on
 * Selective IDE for Configuration Requests Supported (checked in support).
*/
static bool test_config_set_sel_ide_for_cfg_req(void* test_context, bool enable)
{
  ide_common_test_config_context_t *config_context = (ide_common_test_config_context_t *)test_context;
  TEEIO_ASSERT(config_context->signature == CONFIG_CONTEXT_SIGNATURE);

  pcie_ide_test_group_context_t *group_context = config_context->group_context;
  TEEIO_ASSERT(group_context->common.signature == GROUP_CONTEXT_SIGNATURE);

  TEST_IDE_TYPE ide_type = map_top_type_to_ide_type(group_context->common.top->type);

  ide_common_test_port_context_t* upper_port = &group_context->common.upper_port;
  set_sel_ide_for_cfg_req_in_ecap(upper_port->cfg_space_fd,
                          ide_type,
                          upper_port->ide_id,
                          upper_port->ecap_offset,
                          enable);

  if(enable && !test_config_is_sel_ide_for_cfg_req_set(upper_port, ide_type)) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "%s is not enabled in rootport (%s).\n",
                m_config_name, upper_port->port ? upper_port->port->bdf : "n/a"));

    teeio_record_config_item_result(
      IDE_TEST_CONFIGURATION_TYPE_SELECTIVE_IDE_FOR_CONFIG,
      TEEIO_TEST_CONFIG_FUNC_ENABLE,
      TEEIO_TEST_RESULT_FAILED);

    return false;
  }

  teeio_record_config_item_result(
    IDE_TEST_CONFIGURATION_TYPE_SELECTIVE_IDE_FOR_CONFIG,
    enable ? TEEIO_TEST_CONFIG_FUNC_ENABLE : TEEIO_TEST_CONFIG_FUNC_DISABLE,
    TEEIO_TEST_RESULT_PASS);

  return true;
}

/**
 * Check if Selective_IDE for Configuration Request is supported.
*/
static bool test_config_check_sel_ide_for_cfg_req_support(void* test_context)
{
  ide_common_test_config_context_t *config_context = (ide_common_test_config_context_t *)test_context;
  TEEIO_ASSERT(config_context->signature == CONFIG_CONTEXT_SIGNATURE);

  pcie_ide_test_group_context_t *group_context = config_context->group_context;
  TEEIO_ASSERT(group_context->common.signature == GROUP_CONTEXT_SIGNATURE);

  TEST_IDE_TYPE ide_type = map_top_type_to_ide_type(group_context->common.top->type);
  if(ide_type != TEST_IDE_TYPE_SEL_IDE) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "\"%s\" is not avaible in %s\n", m_config_name, m_ide_type_name[ide_type]));

    teeio_record_config_item_result(
      IDE_TEST_CONFIGURATION_TYPE_SELECTIVE_IDE_FOR_CONFIG,
      TEEIO_TEST_CONFIG_FUNC_SUPPORT,
      TEEIO_TEST_RESULT_FAILED);

    return false;
  }

  PCIE_IDE_CAP *upper_cap = &group_context->common.upper_port.ide_cap;
  PCIE_IDE_CAP *lower_cap = &group_context->common.lower_port.ide_cap;
  bool supported = upper_cap->sel_ide_cfg_req_supported && lower_cap->sel_ide_cfg_req_supported;
  TEEIO_DEBUG((TEEIO_DEBUG_INFO, "%s is %s.\n", m_config_name, supported ? "supported" : "NOT supported"));

  teeio_record_config_item_result(
    IDE_TEST_CONFIGURATION_TYPE_SELECTIVE_IDE_FOR_CONFIG,
    TEEIO_TEST_CONFIG_FUNC_SUPPORT,
    supported ? TEEIO_TEST_RESULT_PASS : TEEIO_TEST_RESULT_FAILED);

  return supported;
}

// selective_ide test sel_ide_for_cfg_req
bool pcie_ide_test_config_enable_sel_ide_for_cfg_req(void *test_context)
{
  return test_config_set_sel_ide_for_cfg_req(test_context, true);
}

bool pcie_ide_test_config_disable_sel_ide_for_cfg_req(void *test_context)
{
  return test_config_set_sel_ide_for_cfg_req(test_context, false);
}

bool pcie_ide_test_config_support_sel_ide_for_cfg_req(void *test_context)
{
  return test_config_check_sel_ide_for_cfg_req_support(test_context);
}

bool pcie_ide_test_config_check_sel_ide_for_cfg_req(void *test_context)
{
  ide_common_test_config_context_t *config_context = (ide_common_test_config_context_t *)test_context;
  TEEIO_ASSERT(config_context->signature == CONFIG_CONTEXT_SIGNATURE);

  pcie_ide_test_group_context_t *group_context = config_context->group_context;
  TEEIO_ASSERT(group_context->common.signature == GROUP_CONTEXT_SIGNATURE);

  TEST_IDE_TYPE ide_type = map_top_type_to_ide_type(group_context->common.top->type);
  TEEIO_ASSERT(ide_type == TEST_IDE_TYPE_SEL_IDE);

  bool pass = test_config_is_sel_ide_for_cfg_req_set(&group_context->common.upper_port, ide_type);
  if(pass) {
    TEEIO_DEBUG((TEEIO_DEBUG_INFO, "Check %s pass\n", m_config_name));
  } else {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "Check %s failed\n", m_config_name));
  }

  teeio_record_config_item_result(
    IDE_TEST_CONFIGURATION_TYPE_SELECTIVE_IDE_FOR_CONFIG,
    TEEIO_TEST_CONFIG_FUNC_CHECK,
    pass ? TEEIO_TEST_RESULT_PASS : TEEIO_TEST_RESULT_FAILED);

  return pass;
}
