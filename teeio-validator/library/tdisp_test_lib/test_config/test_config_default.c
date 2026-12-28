/**
 *  Copyright Notice:
 *  Copyright 2024 Intel. All rights reserved.
 *  License: BSD 3-Clause License.
 **/

#include <stdbool.h>

#include "hal/base.h"
#include "hal/library/debuglib.h"

#include "ide_test.h"
#include "pcie.h"
#include "helperlib.h"
#include "teeio_debug.h"
#include "pcie_ide_lib.h"
#include "pcie_ide_test_lib.h"

bool test_config_enable_common (void *test_context);
bool test_config_check_common (void *test_context, const char *assertion_msg);
bool test_config_support_common (void *test_context);

/**
 * Set or clear Default Stream of the Selective IDE Stream of the device.
 *
 * PCIe Base 6.2 section 11.3.8: the device must fail LOCK_INTERFACE_REQUEST if
 * the default stream does not match the Stream ID in the request or if more
 * than one IDE configuration register is configured as the default stream.
 * Default Stream is defined for Endpoint Upstream Ports only, and the partner
 * port of a default stream must be the Root Port (section 7.9.26.5.2). So it
 * is set on the lower port of a Selective IDE topology only, and not for a P2P
 * connection.
 */
static bool tdisp_test_config_set_default_stream (void *test_context, bool enable)
{
	ide_common_test_config_context_t *config_context =
		(ide_common_test_config_context_t*) test_context;
	TEEIO_ASSERT (config_context->signature == CONFIG_CONTEXT_SIGNATURE);

	pcie_ide_test_group_context_t *group_context = config_context->group_context;
	TEEIO_ASSERT (group_context->common.signature == GROUP_CONTEXT_SIGNATURE);

	if (group_context->common.top->type != IDE_TEST_TOPOLOGY_TYPE_SEL_IDE ||
	    group_context->common.top->connection == IDE_TEST_CONNECT_P2P) {
		return true;
	}

	ide_common_test_port_context_t *lower_port = &group_context->common.lower_port;
	if (!set_default_stream_in_ecap (lower_port->cfg_space_fd, lower_port->ide_id,
					 lower_port->ecap_offset, enable)) {
		TEEIO_DEBUG ((TEEIO_DEBUG_ERROR, "Failed to %s Default Stream in device (%s).\n",
			      enable ? "set" : "clear",
			      lower_port->port ? lower_port->port->bdf : "n/a"));
		return false;
	}

	return true;
}

bool tdisp_test_config_default_enable_common (void *test_context)
{
	if (!test_config_enable_common (test_context)) {
		return false;
	}

	if (!tdisp_test_config_set_default_stream (test_context, true)) {
		teeio_record_config_item_result (IDE_TEST_CONFIGURATION_TYPE_DEFAULT,
						 TEEIO_TEST_CONFIG_FUNC_ENABLE,
						 TEEIO_TEST_RESULT_FAILED);
		return false;
	}

	return true;
}

bool tdisp_test_config_default_disable_common (void *test_context)
{
	return tdisp_test_config_set_default_stream (test_context, false);
}

bool tdisp_test_config_default_support_common (void *test_context)
{
	return test_config_support_common (test_context);
}

bool tdisp_test_config_default_check_common (void *test_context)
{
	return test_config_check_common (test_context, "Check Common Assertion");
}
