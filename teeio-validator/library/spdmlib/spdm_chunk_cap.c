/**
 *  Copyright Notice:
 *  Copyright 2026 Intel. All rights reserved.
 *  License: BSD 3-Clause License.
 **/

#include "teeio_validator.h"
#include "teeio_spdmlib.h"
#include "industry_standard/pcidoe.h"

/*
 * The SPDM responder conformance tests set the requester capability flags without
 * CHUNK_CAP. PQC messages (ML-KEM encapsulation key, ML-DSA signature) are larger than
 * the DataTransferSize of the responder, so they only fit with chunking.
 *
 * The tests set the flags before GET_VERSION and libspdm reads them when it builds
 * GET_CAPABILITIES. So CHUNK_CAP is added when GET_VERSION is sent, without changing the
 * test library.
 */

static bool m_chunk_cap_enabled;

void teeio_spdm_set_chunk_cap(bool enable)
{
    m_chunk_cap_enabled = enable && teeio_spdm_pqc_algorithms_requested();
}

void teeio_spdm_chunk_cap_on_send(void *spdm_context, size_t doe_message_size,
                                  const void *doe_message)
{
    const pci_doe_data_object_header_t *doe_header = doe_message;
    const spdm_message_header_t *spdm_header;
    libspdm_data_parameter_t parameter;
    uint32_t flags;
    size_t data_size;

    if (!m_chunk_cap_enabled || doe_message == NULL ||
        doe_message_size < sizeof(*doe_header) + sizeof(*spdm_header)) {
        return;
    }

    spdm_header = (const spdm_message_header_t *)(doe_header + 1);
    if (doe_header->data_object_type != PCI_DOE_DATA_OBJECT_TYPE_SPDM ||
        spdm_header->request_response_code != SPDM_GET_VERSION) {
        return;
    }

    libspdm_zero_mem(&parameter, sizeof(parameter));
    parameter.location = LIBSPDM_DATA_LOCATION_LOCAL;
    flags = 0;
    data_size = sizeof(flags);
    if (LIBSPDM_STATUS_IS_ERROR(libspdm_get_data(spdm_context, LIBSPDM_DATA_CAPABILITY_FLAGS,
                                                 &parameter, &flags, &data_size))) {
        return;
    }

    flags |= SPDM_GET_CAPABILITIES_REQUEST_FLAGS_CHUNK_CAP;
    if (LIBSPDM_STATUS_IS_ERROR(libspdm_set_data(spdm_context, LIBSPDM_DATA_CAPABILITY_FLAGS,
                                                 &parameter, &flags, sizeof(flags)))) {
        TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "Failed to add CHUNK_CAP to the requester flags\n"));
    }
}
