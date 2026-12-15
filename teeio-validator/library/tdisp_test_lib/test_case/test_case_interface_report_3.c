/**
 *  Copyright Notice:
 *  Copyright 2024 Intel. All rights reserved.
 *  License: BSD 3-Clause License.
 **/

#include "ide_test.h"
#include "tdisp_test_internal.h"
#include "teeio_debug.h"
#include "hal/library/memlib.h"
#include "industry_standard/pci_idekm.h"

/* *INDENT-OFF* */
#include "library/spdm_transport_pcidoe_lib.h"	// Note: this header file has to be before pci_tdisp_requester_lib.h
#include "library/pci_tdisp_requester_lib.h"
/* *INDENT-ON* */

extern pci_tdisp_interface_id_t g_tdisp_interface_id;

static const char *mAssertion[] = {
	"tdisp_send_receive_data",
	"sizeof(TdispMessage) = 0x%x",
	"TdispMessage.TDISPVersion = 0x%x",
	"TdispMessage.MessageType = 0x%x",
	"TdispMessage.INTERFACE_ID = 0x%x",
	"TdispMessage.ERROR_CODE = 0x%x",
	"TdispMessage.TDI_STATE = 0x%x"
};
static bool setup_success = false;


bool tdisp_test_interface_report_3_setup (void *test_context)
{
	pci_tdisp_version_response_mine_t get_version_response;
	size_t response_size = sizeof (get_version_response);

	if (!tdisp_test_get_version (test_context, g_tdisp_interface_id.function_id,
		&get_version_response,
		&response_size) || (response_size != sizeof (pci_tdisp_version_response_mine_t))) {
		TEEIO_DEBUG ((TEEIO_DEBUG_ERROR,
			"tdisp_test_interface_report_1_setup get_version failed.\n"));

		return false;
	}

	pci_tdisp_capabilities_response_t get_capabilities_response;

	response_size = sizeof (get_capabilities_response);
	if (!tdisp_test_get_capabilities (test_context, g_tdisp_interface_id.function_id,
		&get_capabilities_response,
		&response_size) || (response_size != sizeof (pci_tdisp_capabilities_response_t))) {
		TEEIO_DEBUG ((TEEIO_DEBUG_ERROR,
			"tdisp_test_interface_report_1_setup get_capabilities failed.\n"));

		return false;
	}

	if (!tdisp_test_set_ide_stream (test_context, PCI_IDE_KM_KEY_SET_K0)) {
		TEEIO_DEBUG ((TEEIO_DEBUG_ERROR,
			"tdisp_test_interface_report_1_setup set_ide_stream failed.\n"));

		return false;
	}

	pci_tdisp_lock_interface_response_t lock_interface_response;

	response_size = sizeof (lock_interface_response);
	if (!tdisp_test_lock_interface (test_context, g_tdisp_interface_id.function_id,
		get_capabilities_response.rsp_caps.lock_interface_flags_supported, &lock_interface_response,
		&response_size) || (response_size != sizeof (pci_tdisp_lock_interface_response_t))) {
		TEEIO_DEBUG ((TEEIO_DEBUG_ERROR,
			"tdisp_test_interface_report_1_setup lock_interface failed.\n"));

		return false;
	}

	pci_tdisp_device_interface_state_response_t get_state_response;

	response_size = sizeof (get_state_response);
	if (!tdisp_test_get_state (test_context, g_tdisp_interface_id.function_id, &get_state_response,
		&response_size) ||
		(response_size != sizeof (pci_tdisp_device_interface_state_response_t))) {
		TEEIO_DEBUG ((TEEIO_DEBUG_ERROR,
			"tdisp_test_interface_report_1_setup get_state failed.\n"));

		return false;
	}

	if (get_state_response.tdi_state != PCI_TDISP_INTERFACE_STATE_CONFIG_LOCKED) {
		// Skip the test
		ide_common_test_case_context_t *case_context =
			(ide_common_test_case_context_t*) test_context;

		case_context->action = IDE_COMMON_TEST_ACTION_SKIP;

		return setup_success = true;
	}

	return setup_success = true;
}

void tdisp_test_interface_report_3_run (void *test_context)
{
	assert_context (test_context);

	ide_common_test_case_context_t *case_context =
		(ide_common_test_case_context_t*) test_context;
	pcie_ide_test_group_context_t *group_context =
		case_context->group_context;

	ide_run_test_case_t *test_case = case_context->test_case;

	TEEIO_ASSERT (test_case);
	int case_class = test_case->class_id;
	int case_id = test_case->case_id;

	libspdm_return_t status;
	pci_tdisp_get_device_interface_report_request_t request;
	size_t request_size;
	pci_tdisp_error_response_t response;
	size_t response_size;

	libspdm_zero_mem (&request, sizeof (request));
	request.header.version = PCI_TDISP_MESSAGE_VERSION_10;
	request.header.message_type = PCI_TDISP_GET_DEVICE_INTERFACE_REPORT;
	request.header.interface_id.function_id = g_tdisp_interface_id.function_id;
	request.offset = 0xFFFF;
	request.length = 0x1;

	request_size = sizeof (request);
	response_size = sizeof (response);
	status = pci_tdisp_send_receive_data (group_context->spdm_doe.spdm_context,
		&group_context->spdm_doe.session_id, &request, request_size, &response, &response_size);

	bool res = !LIBSPDM_STATUS_IS_ERROR (status);
	teeio_test_result_t assertion_result = res ? TEEIO_TEST_RESULT_PASS : TEEIO_TEST_RESULT_FAILED;

	if(!res) {
		teeio_record_assertion_result (case_class, case_id, 0, IDE_COMMON_TEST_CASE_ASSERTION_TYPE_TEST,
			assertion_result, mAssertion[0]);
		return;
	}

	res = (response_size == sizeof (pci_tdisp_error_response_t));
	assertion_result = res ? TEEIO_TEST_RESULT_PASS : TEEIO_TEST_RESULT_FAILED;
	teeio_record_assertion_result (case_class, case_id, 1, IDE_COMMON_TEST_CASE_ASSERTION_TYPE_TEST,
		assertion_result, mAssertion[1], response_size);
	if(!res) {
		return;
	}

	res = (response.header.version == PCI_TDISP_MESSAGE_VERSION_10);
	assertion_result = res ? TEEIO_TEST_RESULT_PASS : TEEIO_TEST_RESULT_FAILED;
	teeio_record_assertion_result (case_class, case_id, 2, IDE_COMMON_TEST_CASE_ASSERTION_TYPE_TEST,
		assertion_result, mAssertion[2], response.header.version);

	res = (response.header.message_type == PCI_TDISP_ERROR);
	assertion_result = res ? TEEIO_TEST_RESULT_PASS : TEEIO_TEST_RESULT_FAILED;
	teeio_record_assertion_result (case_class, case_id, 3, IDE_COMMON_TEST_CASE_ASSERTION_TYPE_TEST,
		assertion_result, mAssertion[3], response.header.message_type);

	res = (response.header.interface_id.function_id == g_tdisp_interface_id.function_id);
	assertion_result = res ? TEEIO_TEST_RESULT_PASS : TEEIO_TEST_RESULT_FAILED;
	teeio_record_assertion_result (case_class, case_id, 4, IDE_COMMON_TEST_CASE_ASSERTION_TYPE_TEST,
		assertion_result, mAssertion[4], response.header.interface_id.function_id);

	res = (response.error_code == PCI_TDISP_ERROR_CODE_INVALID_REQUEST);
	assertion_result = res ? TEEIO_TEST_RESULT_PASS : TEEIO_TEST_RESULT_FAILED;
	teeio_record_assertion_result (case_class, case_id, 5, IDE_COMMON_TEST_CASE_ASSERTION_TYPE_TEST,
		assertion_result, mAssertion[5], response.error_code);

	pci_tdisp_device_interface_state_response_t get_state_response;

	response_size = sizeof (get_state_response);
	if (!tdisp_test_get_state (test_context, g_tdisp_interface_id.function_id, &get_state_response,
		&response_size)) {
		TEEIO_DEBUG ((TEEIO_DEBUG_ERROR,
			"tdisp_test_lock_interface_3_run get_state failed.\n"));
		teeio_record_assertion_result (case_class, case_id, 6, IDE_COMMON_TEST_CASE_ASSERTION_TYPE_TEST,
			TEEIO_TEST_RESULT_FAILED, "tdisp_test_get_state failed.");

		return;
	}

	res = (get_state_response.tdi_state == PCI_TDISP_INTERFACE_STATE_CONFIG_LOCKED);
	assertion_result = res ? TEEIO_TEST_RESULT_PASS : TEEIO_TEST_RESULT_FAILED;
	teeio_record_assertion_result (case_class, case_id, 6, IDE_COMMON_TEST_CASE_ASSERTION_TYPE_TEST,
		assertion_result, mAssertion[6], get_state_response.tdi_state);

	return;
}

void tdisp_test_interface_report_3_teardown (void *test_context)
{
	if (setup_success) {
		pci_tdisp_stop_interface_response_t response;
		size_t response_size = sizeof (response);

		tdisp_test_stop_interface (test_context, g_tdisp_interface_id.function_id, &response,
			&response_size);
	}

	tdisp_test_stop_ide_stream (test_context);
}
