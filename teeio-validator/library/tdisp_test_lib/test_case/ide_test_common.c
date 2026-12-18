/**
 *  Copyright Notice:
 *  Copyright 2024 Intel. All rights reserved.
 *  License: BSD 3-Clause License.
 **/

#include "ide_test.h"
#include "pcie_ide_test_lib.h"
#include "tdisp_test_internal.h"
#include "teeio_debug.h"
#include "pcie_ide_lib.h"

bool setup_ide_stream (void *doe_context, void *spdm_context, uint32_t *session_id,
	uint8_t *kcbar_addr, uint8_t stream_id, uint8_t ks, ide_key_set_t *k_set,
	uint8_t rp_stream_index, uint8_t port_index, IDE_TEST_TOPOLOGY_TYPE top_type,
	ide_common_test_port_context_t *upper_port, ide_common_test_port_context_t *lower_port,
	bool skip_ksetgo);
bool pcie_ide_key_set_stop_all (void *doe_context, void *spdm_context, uint32_t *session_id,
	uint8_t stream_id, uint8_t ks, uint8_t port_index);

// The key set that a test case activated, so that its teardown can stop it.
static bool m_ide_stream_set;
static uint8_t m_ide_stream_ks;

bool tdisp_test_set_ide_stream (void *test_context, uint8_t ks)
{
	assert_context (test_context);

	ide_common_test_case_context_t *case_context =
		(ide_common_test_case_context_t*) test_context;
	pcie_ide_test_group_context_t *group_context = case_context->group_context;

	// The stream goes to the partner endpoint, with the port_index queried in the group setup.
	if (group_context->common.top->connection == IDE_TEST_CONNECT_P2P) {
		return pcie_ide_setup_stream (group_context, ks, false);
	}

	// Setup parameters
	void *doe_context = group_context->spdm_doe.doe_context;
	void *spdm_context = group_context->spdm_doe.spdm_context;
	uint32_t *session_id = &group_context->spdm_doe.session_id;
	uint8_t *kcbar_addr = group_context->common.upper_port.mapped_kcbar_addr;
	uint8_t stream_id = group_context->stream_id;
	ide_key_set_t *k_set = &group_context->k_set;
	uint8_t rp_stream_index = group_context->rp_stream_index;
	uint8_t port_index = 0;
	IDE_TEST_TOPOLOGY_TYPE top_type = IDE_TEST_TOPOLOGY_TYPE_SEL_IDE;
	ide_common_test_port_context_t *upper_port = &group_context->common.upper_port;
	ide_common_test_port_context_t *lower_port = &group_context->common.lower_port;

	// a failed setup can leave a part of the keys active, so stop them in the teardown too
	m_ide_stream_set = true;
	m_ide_stream_ks = ks;

	return setup_ide_stream (doe_context, spdm_context, session_id, kcbar_addr, stream_id, ks,
		k_set, rp_stream_index, port_index, top_type, upper_port, lower_port, false);
}

/*
 * Disable the selective IDE stream and send K_SET_STOP for all sub-streams in both
 * directions, so that the next test case in the same SPDM session starts without
 * active IDE keys. Call it after STOP_INTERFACE: the TDI must not be in CONFIG_LOCKED
 * or RUN when the keys stop.
 */
void tdisp_test_stop_ide_stream (void *test_context)
{
	if (!m_ide_stream_set) {
		return;
	}
	m_ide_stream_set = false;

	assert_context (test_context);

	ide_common_test_case_context_t *case_context =
		(ide_common_test_case_context_t*) test_context;
	pcie_ide_test_group_context_t *group_context = case_context->group_context;
	ide_common_test_port_context_t *upper_port = &group_context->common.upper_port;
	ide_common_test_port_context_t *lower_port = &group_context->common.lower_port;

	enable_ide_stream_in_ecap (lower_port->cfg_space_fd, lower_port->ecap_offset,
		TEST_IDE_TYPE_SEL_IDE, lower_port->ide_id, false);
	enable_rootport_ide_stream (upper_port->cfg_space_fd, upper_port->ecap_offset,
		TEST_IDE_TYPE_SEL_IDE, upper_port->ide_id, upper_port->mapped_kcbar_addr,
		group_context->rp_stream_index, false);

	if (!pcie_ide_key_set_stop_all (group_context->spdm_doe.doe_context,
		group_context->spdm_doe.spdm_context, &group_context->spdm_doe.session_id,
		group_context->stream_id, m_ide_stream_ks, 0)) {
		TEEIO_DEBUG ((TEEIO_DEBUG_ERROR, "tdisp_test_stop_ide_stream: K_SET_STOP failed.\n"));
	}
}
