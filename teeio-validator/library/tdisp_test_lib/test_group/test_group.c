/**
 *  Copyright Notice:
 *  Copyright 2024 Intel. All rights reserved.
 *  License: BSD 3-Clause License.
 **/

#include <stdlib.h>
#include "ide_test.h"
#include "pcie_ide_test_lib.h"

bool scan_devices (void *context);
bool init_dev_port (void *context);
bool init_root_port (void *context);
void* spdm_client_init ();
bool spdm_connect (void *spdm_context, uint32_t *session_id);
bool spdm_stop (void *spdm_context, uint32_t session_id);
void close_dev_port (ide_common_test_port_context_t *port, IDE_TEST_TOPOLOGY_TYPE type);
void close_root_port (void *context);

/**
 * This function works to setup selective_ide and link_ide
 *
 * 1. open cofiguration_space and find the ecap_offset
 * 2. map kcbar to user space
 * 3. initialize spdm_context and doe_context
 * 4. setup spdm_session
 */
static bool common_test_group_setup (void *test_context)
{
	bool ret = false;

	pcie_ide_test_group_context_t *context = (pcie_ide_test_group_context_t*) test_context;

	TEEIO_ASSERT (context->common.signature == GROUP_CONTEXT_SIGNATURE);

	// first scan devices
	if (!scan_devices (test_context)) {
		return false;
	}

	IDE_TEST_TOPOLOGY *top = context->common.top;

	// The partner endpoint (upper_port) replaces the root port.
	// The TDISP messages go to the device under test (lower_port).
	if (top->connection == IDE_TEST_CONNECT_P2P) {
		return pcie_ide_p2p_open (context);
	}

	// initialize lower_port
	ret = init_dev_port (context);
	if (!ret) {
		return false;
	}

	if ((top->connection == IDE_TEST_CONNECT_DIRECT) ||
		(top->connection == IDE_TEST_CONNECT_SWITCH)) {
		ret = init_root_port (context);
	}
	else {
		ret = false;
	}

	if (!ret) {
		return false;
	}

	// init spdm_context
	void *spdm_context = spdm_client_init ();

	TEEIO_ASSERT (spdm_context != NULL);

	uint32_t session_id = 0;

	ret = spdm_connect (spdm_context, &session_id);
	TEEIO_ASSERT (ret);

	context->spdm_doe.spdm_context = spdm_context;
	context->spdm_doe.session_id = session_id;

	return true;
}

static bool common_test_group_teardown (void *test_context)
{
	pcie_ide_test_group_context_t *context = (pcie_ide_test_group_context_t*) test_context;

	TEEIO_ASSERT (context->common.signature == GROUP_CONTEXT_SIGNATURE);

	IDE_TEST_TOPOLOGY *top = context->common.top;

	if (top->connection == IDE_TEST_CONNECT_P2P) {
		pcie_ide_p2p_close (context);
		return true;
	}

	// close spdm_session and free spdm_context
	if (context->spdm_doe.spdm_context != NULL) {
		spdm_stop (context->spdm_doe.spdm_context, context->spdm_doe.session_id);
		free (context->spdm_doe.spdm_context);
		context->spdm_doe.spdm_context = NULL;
		context->spdm_doe.session_id = 0;
	}

	// close ports
	close_dev_port (&context->common.lower_port, top->type);

	if ((top->connection == IDE_TEST_CONNECT_DIRECT) ||
		(top->connection == IDE_TEST_CONNECT_SWITCH)) {
		close_root_port (context);
	}

	return true;
}

bool tdisp_test_group_setup_sel (void *test_context)
{
	return common_test_group_setup (test_context);
}

bool tdisp_test_group_teardown_sel (void *test_context)
{
	return common_test_group_teardown (test_context);
}
