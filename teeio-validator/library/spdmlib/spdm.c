/**
 *  Copyright Notice:
 *  Copyright 2023-2024 Intel. All rights reserved.
 *  License: BSD 3-Clause License.
 **/

#include "teeio_validator.h"
#include "teeio_spdmlib.h"
#include "hal/library/cryptlib.h"
#include "library/spdm_crypt_lib.h"

void *m_spdm_context;
void *m_scratch_buffer;
extern int m_dev_fp;
extern uint32_t g_doe_extended_offset;

// LIBSPDM_DATA_APP_CONTEXT_DATA of the contexts made by spdm_client_init_with_doe.
// doe_device is the first member, so pci_doe.c can use the pointer as teeio_doe_device_t.
typedef struct {
    teeio_doe_device_t doe_device;
    void *scratch_buffer;
} teeio_spdm_app_context_t;

static teeio_spdm_app_context_t *teeio_spdm_get_app_context(void *spdm_context)
{
    libspdm_data_parameter_t parameter;
    void *app_context_data = NULL;
    size_t data_size = sizeof(app_context_data);

    libspdm_zero_mem(&parameter, sizeof(parameter));
    parameter.location = LIBSPDM_DATA_LOCATION_LOCAL;
    if (LIBSPDM_STATUS_IS_ERROR(libspdm_get_data(spdm_context, LIBSPDM_DATA_APP_CONTEXT_DATA,
                                                 &parameter, &app_context_data, &data_size))) {
        return NULL;
    }

    return (teeio_spdm_app_context_t *)app_context_data;
}

static uint8_t m_requested_spdm_version;
static uint32_t m_pqc_asym_algo;
static uint32_t m_kem_alg;

typedef struct {
    uint32_t pqc_asym_algo;
    size_t nid;
} teeio_spdm_pqc_asym_nid_t;

static const teeio_spdm_pqc_asym_nid_t m_pqc_asym_nids[] = {
    {SPDM_ALGORITHMS_PQC_ASYM_ALGO_ML_DSA_44,
     LIBSPDM_CRYPTO_NID_ML_DSA_44},
    {SPDM_ALGORITHMS_PQC_ASYM_ALGO_ML_DSA_65,
     LIBSPDM_CRYPTO_NID_ML_DSA_65},
    {SPDM_ALGORITHMS_PQC_ASYM_ALGO_ML_DSA_87,
     LIBSPDM_CRYPTO_NID_ML_DSA_87},
    {SPDM_ALGORITHMS_PQC_ASYM_ALGO_SLH_DSA_SHA2_128S,
     LIBSPDM_CRYPTO_NID_SLH_DSA_SHA2_128S},
    {SPDM_ALGORITHMS_PQC_ASYM_ALGO_SLH_DSA_SHAKE_128S,
     LIBSPDM_CRYPTO_NID_SLH_DSA_SHAKE_128S},
    {SPDM_ALGORITHMS_PQC_ASYM_ALGO_SLH_DSA_SHA2_128F,
     LIBSPDM_CRYPTO_NID_SLH_DSA_SHA2_128F},
    {SPDM_ALGORITHMS_PQC_ASYM_ALGO_SLH_DSA_SHAKE_128F,
     LIBSPDM_CRYPTO_NID_SLH_DSA_SHAKE_128F},
    {SPDM_ALGORITHMS_PQC_ASYM_ALGO_SLH_DSA_SHA2_192S,
     LIBSPDM_CRYPTO_NID_SLH_DSA_SHA2_192S},
    {SPDM_ALGORITHMS_PQC_ASYM_ALGO_SLH_DSA_SHAKE_192S,
     LIBSPDM_CRYPTO_NID_SLH_DSA_SHAKE_192S},
    {SPDM_ALGORITHMS_PQC_ASYM_ALGO_SLH_DSA_SHA2_192F,
     LIBSPDM_CRYPTO_NID_SLH_DSA_SHA2_192F},
    {SPDM_ALGORITHMS_PQC_ASYM_ALGO_SLH_DSA_SHAKE_192F,
     LIBSPDM_CRYPTO_NID_SLH_DSA_SHAKE_192F},
    {SPDM_ALGORITHMS_PQC_ASYM_ALGO_SLH_DSA_SHA2_256S,
     LIBSPDM_CRYPTO_NID_SLH_DSA_SHA2_256S},
    {SPDM_ALGORITHMS_PQC_ASYM_ALGO_SLH_DSA_SHAKE_256S,
     LIBSPDM_CRYPTO_NID_SLH_DSA_SHAKE_256S},
    {SPDM_ALGORITHMS_PQC_ASYM_ALGO_SLH_DSA_SHA2_256F,
     LIBSPDM_CRYPTO_NID_SLH_DSA_SHA2_256F},
    {SPDM_ALGORITHMS_PQC_ASYM_ALGO_SLH_DSA_SHAKE_256F,
     LIBSPDM_CRYPTO_NID_SLH_DSA_SHAKE_256F},
};

bool libspdm_write_output_file(const char *file_name, const void *file_data,
                               size_t file_size);

typedef struct {
    size_t cert_chain_size;
    uint8_t cert_chain[LIBSPDM_MAX_CERT_CHAIN_SIZE];
} spdm_attester_cert_chain_struct_t;

libspdm_return_t device_doe_send_message(
    void *spdm_context,
    size_t request_size,
    const void *request,
    uint64_t timeout);

libspdm_return_t device_doe_receive_message(
    void *spdm_context,
    size_t *response_size,
    void **response,
    uint64_t timeout);

libspdm_return_t spdm_device_acquire_sender_buffer (
    void *context, void **msg_buf_ptr);

void spdm_device_release_sender_buffer (
    void *context, const void *msg_buf_ptr);

libspdm_return_t spdm_device_acquire_receiver_buffer (
    void *context, void **msg_buf_ptr);

void spdm_device_release_receiver_buffer (
    void *context, const void *msg_buf_ptr);

libspdm_return_t pci_doe_process_session_test(void *spdm_context, uint32_t session_id);

void teeio_spdm_set_version(uint8_t spdm_version)
{
    m_requested_spdm_version = spdm_version;
}

bool teeio_spdm_apply_version_override(void *spdm_context)
{
    libspdm_data_parameter_t parameter;
    libspdm_return_t status;
    spdm_version_number_t spdm_version;

    if (m_requested_spdm_version == 0) {
        TEEIO_DEBUG((TEEIO_DEBUG_INFO, "Requested SPDM version: auto\n"));
        return true;
    }

    if (m_requested_spdm_version < SPDM_MESSAGE_VERSION_10 ||
        m_requested_spdm_version > SPDM_MESSAGE_VERSION_14) {
        TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "Unsupported requested SPDM version: 0x%02x\n",
                     m_requested_spdm_version));
        return false;
    }

    libspdm_zero_mem(&parameter, sizeof(parameter));
    parameter.location = LIBSPDM_DATA_LOCATION_LOCAL;
    spdm_version = (spdm_version_number_t)m_requested_spdm_version <<
                   SPDM_VERSION_NUMBER_SHIFT_BIT;
    status = libspdm_set_data(spdm_context, LIBSPDM_DATA_SPDM_VERSION,
                              &parameter, &spdm_version, sizeof(spdm_version));
    if (LIBSPDM_STATUS_IS_ERROR(status)) {
        TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "Failed to request SPDM version 0x%02x: 0x%x\n",
                     m_requested_spdm_version, (uint32_t)status));
        return false;
    }

    TEEIO_DEBUG((TEEIO_DEBUG_INFO, "Requested SPDM version: %u.%u (0x%02x)\n",
                 m_requested_spdm_version >> 4, m_requested_spdm_version & 0x0f,
                 m_requested_spdm_version));
    return true;
}

void teeio_spdm_log_negotiated_version(void *spdm_context)
{
    libspdm_data_parameter_t parameter;
    libspdm_return_t status;
    spdm_version_number_t spdm_version;
    size_t data_size;
    uint8_t negotiated_version;

    libspdm_zero_mem(&parameter, sizeof(parameter));
    parameter.location = LIBSPDM_DATA_LOCATION_CONNECTION;
    data_size = sizeof(spdm_version);
    status = libspdm_get_data(spdm_context, LIBSPDM_DATA_SPDM_VERSION,
                              &parameter, &spdm_version, &data_size);
    if (LIBSPDM_STATUS_IS_ERROR(status) || data_size != sizeof(spdm_version)) {
        TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "Failed to read negotiated SPDM version: 0x%x\n",
                     (uint32_t)status));
        return;
    }

    negotiated_version = (uint8_t)(spdm_version >> SPDM_VERSION_NUMBER_SHIFT_BIT);
    TEEIO_DEBUG((TEEIO_DEBUG_INFO, "Negotiated SPDM version: %u.%u (0x%02x)\n",
                 negotiated_version >> 4, negotiated_version & 0x0f,
                 negotiated_version));
}

/* Creating a context proves that the crypto backend implements the algorithm. */
bool teeio_spdm_is_pqc_asym_algo_supported(uint32_t pqc_asym_algo)
{
    void *context = NULL;
    size_t nid = LIBSPDM_CRYPTO_NID_NULL;
    size_t index;

    if (libspdm_get_pqc_asym_signature_size(pqc_asym_algo) == 0) {
        return false;
    }
    for (index = 0; index < LIBSPDM_ARRAY_SIZE(m_pqc_asym_nids); index++) {
        if (m_pqc_asym_nids[index].pqc_asym_algo == pqc_asym_algo) {
            nid = m_pqc_asym_nids[index].nid;
        }
    }

    switch (pqc_asym_algo) {
    case SPDM_ALGORITHMS_PQC_ASYM_ALGO_ML_DSA_44:
    case SPDM_ALGORITHMS_PQC_ASYM_ALGO_ML_DSA_65:
    case SPDM_ALGORITHMS_PQC_ASYM_ALGO_ML_DSA_87:
#if LIBSPDM_ML_DSA_SUPPORT
        context = libspdm_mldsa_new(nid);
#endif
        break;
    default:
#if LIBSPDM_SLH_DSA_SUPPORT
        context = libspdm_slhdsa_new(nid);
#endif
        break;
    }
    if (context == NULL) {
        return false;
    }
    libspdm_pqc_asym_free(pqc_asym_algo, context);
    return true;
}

bool teeio_spdm_is_kem_alg_supported(uint32_t kem_alg)
{
    void *context;

    if (libspdm_get_kem_encap_key_size(kem_alg) == 0) {
        return false;
    }
    context = libspdm_kem_new(SPDM_MESSAGE_VERSION_14 << SPDM_VERSION_NUMBER_SHIFT_BIT,
                              kem_alg, true);
    if (context == NULL) {
        return false;
    }
    libspdm_kem_free(kem_alg, context);
    return true;
}

void teeio_spdm_set_pqc_algorithms(uint32_t pqc_asym_algo, uint32_t kem_alg)
{
    m_pqc_asym_algo = pqc_asym_algo;
    m_kem_alg = kem_alg;
}

bool teeio_spdm_apply_pqc_algorithms(void *spdm_context)
{
    libspdm_data_parameter_t parameter;

    if (m_pqc_asym_algo == 0 && m_kem_alg == 0) {
        return true;
    }

    libspdm_zero_mem(&parameter, sizeof(parameter));
    parameter.location = LIBSPDM_DATA_LOCATION_LOCAL;
    if (LIBSPDM_STATUS_IS_ERROR(libspdm_set_data(spdm_context, LIBSPDM_DATA_PQC_ASYM_ALGO,
                                                 &parameter, &m_pqc_asym_algo,
                                                 sizeof(m_pqc_asym_algo))) ||
        LIBSPDM_STATUS_IS_ERROR(libspdm_set_data(spdm_context, LIBSPDM_DATA_KEM_ALG,
                                                 &parameter, &m_kem_alg, sizeof(m_kem_alg)))) {
        TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "Failed to request the PQC algorithms\n"));
        return false;
    }
    TEEIO_DEBUG((TEEIO_DEBUG_INFO,
                 "Requested PQC algorithms: pqc_asym_algo=0x%08x, kem_alg=0x%08x\n",
                 m_pqc_asym_algo, m_kem_alg));
    return true;
}

void *spdm_client_init(void)
{
    return spdm_client_init_with_doe(m_dev_fp, g_doe_extended_offset);
}

void *spdm_client_init_with_doe(int cfg_space_fd, uint32_t doe_offset)
{
    void *spdm_context;
    libspdm_return_t status;
    libspdm_data_parameter_t parameter;
    uint8_t data8;
    uint16_t data16;
    uint32_t data32;
    size_t scratch_buffer_size;
    size_t app_context_offset;
    teeio_spdm_app_context_t *app_context;

    TEEIO_DEBUG((TEEIO_DEBUG_INFO, "spdm_client_init (cfg_space_fd=%d, doe_offset=0x%04x)\n", cfg_space_fd, doe_offset));

    // The app context (DOE mailbox of the device) is kept behind the libspdm
    // context in the same allocation. So free(spdm_context) also frees it.
    app_context_offset = (libspdm_get_context_size() + sizeof(uint64_t) - 1) & ~(sizeof(uint64_t) - 1);
    m_spdm_context = (void *)malloc(app_context_offset + sizeof(teeio_spdm_app_context_t));
    if (m_spdm_context == NULL) {
        return NULL;
    }
    spdm_context = m_spdm_context;
    libspdm_init_context(spdm_context);

    app_context = (teeio_spdm_app_context_t *)((uint8_t *)spdm_context + app_context_offset);
    app_context->doe_device.cfg_space_fd = cfg_space_fd;
    app_context->doe_device.doe_offset = doe_offset;
    app_context->scratch_buffer = NULL;
    libspdm_zero_mem(&parameter, sizeof(parameter));
    parameter.location = LIBSPDM_DATA_LOCATION_LOCAL;
    status = libspdm_set_data(spdm_context, LIBSPDM_DATA_APP_CONTEXT_DATA, &parameter,
                              &app_context, sizeof(app_context));
    if (LIBSPDM_STATUS_IS_ERROR(status)) {
        free(m_spdm_context);
        m_spdm_context = NULL;
        return NULL;
    }

    libspdm_register_device_io_func(spdm_context, device_doe_send_message,
                                    device_doe_receive_message);
    libspdm_register_transport_layer_func(
            spdm_context,
            LIBSPDM_MAX_SPDM_MSG_SIZE,
            LIBSPDM_TRANSPORT_HEADER_SIZE,
            LIBSPDM_TRANSPORT_TAIL_SIZE,
            libspdm_transport_pci_doe_encode_message,
            libspdm_transport_pci_doe_decode_message);
    libspdm_register_device_buffer_func(spdm_context,
                                        LIBSPDM_SENDER_BUFFER_SIZE,
                                        LIBSPDM_RECEIVER_BUFFER_SIZE,
                                        spdm_device_acquire_sender_buffer,
                                        spdm_device_release_sender_buffer,
                                        spdm_device_acquire_receiver_buffer,
                                        spdm_device_release_receiver_buffer);
    scratch_buffer_size = libspdm_get_sizeof_required_scratch_buffer(m_spdm_context);
    m_scratch_buffer = (void *)malloc(scratch_buffer_size);
    if (m_scratch_buffer == NULL) {
        free(m_spdm_context);
        m_spdm_context = NULL;
        return NULL;
    }
    libspdm_set_scratch_buffer (spdm_context, m_scratch_buffer, scratch_buffer_size);
    app_context->scratch_buffer = m_scratch_buffer;

    if (!teeio_spdm_apply_version_override(spdm_context)) {
        free(m_scratch_buffer);
        m_scratch_buffer = NULL;
        free(m_spdm_context);
        m_spdm_context = NULL;
        return NULL;
    }

    libspdm_zero_mem(&parameter, sizeof(parameter));
    parameter.location = LIBSPDM_DATA_LOCATION_LOCAL;

    data8 = 0;
    libspdm_set_data(spdm_context, LIBSPDM_DATA_CAPABILITY_CT_EXPONENT,
                     &parameter, &data8, sizeof(data8));
    /* clear HBEAT_CAP now, since we dont have timer for send SPDM HBEAT */
    data32 =
        (0 |
        SPDM_GET_CAPABILITIES_REQUEST_FLAGS_CERT_CAP |
        /* SPDM_GET_CAPABILITIES_REQUEST_FLAGS_CHAL_CAP | */
        SPDM_GET_CAPABILITIES_REQUEST_FLAGS_ENCRYPT_CAP |
        SPDM_GET_CAPABILITIES_REQUEST_FLAGS_MAC_CAP |
        /* SPDM_GET_CAPABILITIES_REQUEST_FLAGS_MUT_AUTH_CAP | */
        SPDM_GET_CAPABILITIES_REQUEST_FLAGS_KEY_EX_CAP |
        /* SPDM_GET_CAPABILITIES_REQUEST_FLAGS_PSK_CAP_REQUESTER | */
        SPDM_GET_CAPABILITIES_REQUEST_FLAGS_ENCAP_CAP |
        /* SPDM_GET_CAPABILITIES_REQUEST_FLAGS_HBEAT_CAP | */
        SPDM_GET_CAPABILITIES_REQUEST_FLAGS_KEY_UPD_CAP |
        SPDM_GET_CAPABILITIES_REQUEST_FLAGS_CHUNK_CAP |
        /* SPDM_GET_CAPABILITIES_REQUEST_FLAGS_HANDSHAKE_IN_THE_CLEAR_CAP | */
        /* SPDM_GET_CAPABILITIES_REQUEST_FLAGS_PUB_KEY_ID_CAP | */
        0);
    libspdm_set_data(spdm_context, LIBSPDM_DATA_CAPABILITY_FLAGS, &parameter,
                     &data32, sizeof(data32));

    data8 = SPDM_MEASUREMENT_SPECIFICATION_DMTF;
    libspdm_set_data(spdm_context, LIBSPDM_DATA_MEASUREMENT_SPEC, &parameter,
                     &data8, sizeof(data8));
    data32 = SPDM_ALGORITHMS_BASE_ASYM_ALGO_TPM_ALG_ECDSA_ECC_NIST_P384;
    data32 |= SPDM_ALGORITHMS_BASE_ASYM_ALGO_TPM_ALG_ECDSA_ECC_NIST_P256;
    data32 |= SPDM_ALGORITHMS_BASE_ASYM_ALGO_TPM_ALG_RSASSA_3072;
    libspdm_set_data(spdm_context, LIBSPDM_DATA_BASE_ASYM_ALGO, &parameter,
                     &data32, sizeof(data32));
    data32 = SPDM_ALGORITHMS_BASE_HASH_ALGO_TPM_ALG_SHA_384;
    data32 |= SPDM_ALGORITHMS_BASE_HASH_ALGO_TPM_ALG_SHA_256;
    libspdm_set_data(spdm_context, LIBSPDM_DATA_BASE_HASH_ALGO, &parameter,
                     &data32, sizeof(data32));
    data32 = SPDM_ALGORITHMS_PQC_ASYM_ALGO_ML_DSA_87;
    libspdm_set_data(spdm_context, LIBSPDM_DATA_PQC_ASYM_ALGO, &parameter,
                     &data32, sizeof(data32));
    data16 = SPDM_ALGORITHMS_DHE_NAMED_GROUP_SECP_384_R1;
    data16 |= SPDM_ALGORITHMS_DHE_NAMED_GROUP_SECP_256_R1;
    libspdm_set_data(spdm_context, LIBSPDM_DATA_DHE_NAME_GROUP, &parameter,
                     &data16, sizeof(data16));
    data16 = SPDM_ALGORITHMS_AEAD_CIPHER_SUITE_AES_256_GCM;
    libspdm_set_data(spdm_context, LIBSPDM_DATA_AEAD_CIPHER_SUITE, &parameter,
                     &data16, sizeof(data16));
    data16 = 0;
    libspdm_set_data(spdm_context, LIBSPDM_DATA_REQ_BASE_ASYM_ALG, &parameter,
                     &data16, sizeof(data16));
    data16 = SPDM_ALGORITHMS_KEY_SCHEDULE_SPDM;
    libspdm_set_data(spdm_context, LIBSPDM_DATA_KEY_SCHEDULE, &parameter, &data16,
                     sizeof(data16));
    data8 = SPDM_ALGORITHMS_OPAQUE_DATA_FORMAT_1;
    libspdm_set_data(spdm_context, LIBSPDM_DATA_OTHER_PARAMS_SUPPORT, &parameter,
                     &data8, sizeof(data8));
    data32 = SPDM_ALGORITHMS_KEM_ALG_ML_KEM_1024;
    libspdm_set_data(spdm_context, LIBSPDM_DATA_KEM_ALG, &parameter,
                     &data32, sizeof(data32));

    status = libspdm_init_connection(spdm_context, false);
    if (LIBSPDM_STATUS_IS_ERROR(status)) {
        TEEIO_DEBUG((TEEIO_DEBUG_INFO, "libspdm_init_connection failed with 0x%x\n", (uint32_t)status));
        free(m_spdm_context);
        m_spdm_context = NULL;
        return NULL;
    }

    teeio_spdm_log_negotiated_version(spdm_context);

    return m_spdm_context;
}

/**
 * This function executes SPDM measurement and extend to TPM.
 *
 * @param[in]  spdm_context            The SPDM context for the device.
 **/
libspdm_return_t spdm_send_receive_get_measurement(void *spdm_context,
                                                   const uint32_t *session_id,
                                                   uint8_t slot_id,
                                                   uint8_t *measurement_record,
                                                   uint32_t *measurement_record_length
                                                   )
{
    libspdm_return_t status;
    uint8_t number_of_blocks;
    uint8_t number_of_block;
    uint8_t received_number_of_block;
    uint32_t one_measurement_record_length;
    uint8_t one_measurement_record[LIBSPDM_MAX_MEASUREMENT_RECORD_SIZE];
    uint8_t index;
    uint8_t request_attribute;
    uint32_t measurement_record_offset;

    /* request all at one time.*/

    request_attribute =
            SPDM_GET_MEASUREMENTS_REQUEST_ATTRIBUTES_GENERATE_SIGNATURE;
    status = libspdm_get_measurement(
            spdm_context, session_id, request_attribute,
            SPDM_GET_MEASUREMENTS_REQUEST_MEASUREMENT_OPERATION_ALL_MEASUREMENTS,
            slot_id, NULL, &number_of_block,
            measurement_record_length, measurement_record);
    if (status == LIBSPDM_STATUS_SUCCESS) {
        return status;
    }

    /* use one by one */
    measurement_record_offset = 0;
    request_attribute = 0;

    /* 1. query the total number of measurements available.*/

    status = libspdm_get_measurement(
            spdm_context, session_id, request_attribute,
            SPDM_GET_MEASUREMENTS_REQUEST_MEASUREMENT_OPERATION_TOTAL_NUMBER_OF_MEASUREMENTS,
            slot_id, NULL, &number_of_blocks, NULL, NULL);
    if (LIBSPDM_STATUS_IS_ERROR(status)) {
        return status;
    }
    TEEIO_DEBUG((TEEIO_DEBUG_VERBOSE, "number_of_blocks - 0x%x\n",
                       number_of_blocks));
    received_number_of_block = 0;
    for (index = 1; index <= 0xFE; index++) {
        if (received_number_of_block == number_of_blocks) {
            break;
        }
        TEEIO_DEBUG((TEEIO_DEBUG_VERBOSE, "index - 0x%x\n", index));

        /* 2. query measurement one by one
         * get signature in last message only.*/

        if (received_number_of_block == number_of_blocks - 1) {
            request_attribute = 0 |
                                SPDM_GET_MEASUREMENTS_REQUEST_ATTRIBUTES_GENERATE_SIGNATURE;
        }
        one_measurement_record_length = sizeof(one_measurement_record);
        status = libspdm_get_measurement(
                spdm_context, session_id, request_attribute,
                index, slot_id, NULL, &number_of_block,
                &one_measurement_record_length, one_measurement_record);
        if (LIBSPDM_STATUS_IS_ERROR(status)) {
            continue;
        }
        received_number_of_block += 1;

        TEEIO_ASSERT (*measurement_record_length >= measurement_record_offset);

        if (one_measurement_record_length < *measurement_record_length - measurement_record_offset) {
            libspdm_copy_mem (measurement_record + measurement_record_offset,
                              *measurement_record_length - measurement_record_offset,
                              one_measurement_record,
                              one_measurement_record_length);
            measurement_record_offset += one_measurement_record_length;
        } else {
            return LIBSPDM_STATUS_BUFFER_TOO_SMALL;
        }
    }
    if (received_number_of_block != number_of_blocks) {
        return LIBSPDM_STATUS_INVALID_STATE_PEER;
    }

    *measurement_record_length = measurement_record_offset;

    return LIBSPDM_STATUS_SUCCESS;
}

bool spdm_connect (void *spdm_context, uint32_t *session_id)
{
    libspdm_return_t status;
    uint32_t measurement_record_length;
    uint8_t measurement_record[LIBSPDM_MAX_MEASUREMENT_RECORD_SIZE];
    spdm_attester_cert_chain_struct_t cert_chain;
    uint8_t slot_id;
    // uint32_t session_id;
    uint32_t data32;
    size_t data_size;
    libspdm_data_parameter_t parameter;
    char cert_chain_name[] = "device_cert_chain_0.bin";
    char measurement_name[] = "device_measurement.bin";

    TEEIO_DEBUG((TEEIO_DEBUG_INFO, "spdm_connect\n"));

    /* get cert_chain 0 */
    slot_id = 0;
    cert_chain.cert_chain_size = sizeof(cert_chain.cert_chain);
    libspdm_zero_mem (cert_chain.cert_chain, sizeof(cert_chain.cert_chain));
    status = libspdm_get_certificate (spdm_context, NULL, slot_id,
                                      &cert_chain.cert_chain_size,
                                      cert_chain.cert_chain);
    if (LIBSPDM_STATUS_IS_ERROR(status)) {
        TEEIO_DEBUG((TEEIO_DEBUG_INFO, "libspdm_get_certificate (slot=%d) - %x\n", slot_id, (uint32_t)status));
        return false;
    }
    cert_chain_name[18] = slot_id + '0';
    TEEIO_DEBUG((TEEIO_DEBUG_INFO, "write file - %s\n", cert_chain_name));
    libspdm_write_output_file (cert_chain_name,
                               cert_chain.cert_chain,
                               cert_chain.cert_chain_size);

    /* setup session based on slot 0 */
    status = libspdm_start_session(
                spdm_context, false,
                NULL, 0,
                SPDM_CHALLENGE_REQUEST_NO_MEASUREMENT_SUMMARY_HASH,
                0,
                SPDM_KEY_EXCHANGE_REQUEST_SESSION_POLICY_TERMINATION_POLICY_RUNTIME_UPDATE,
                session_id,
                NULL, NULL);
    if (LIBSPDM_STATUS_IS_ERROR(status)) {
        TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "libspdm_start_session - %x\n", (uint32_t)status));
        return false;
    }

    /* get measurement */
    libspdm_zero_mem(&parameter, sizeof(parameter));
    parameter.location = LIBSPDM_DATA_LOCATION_CONNECTION;
    data_size = sizeof(data32);
    data32 = 0;
    status = libspdm_get_data(spdm_context, LIBSPDM_DATA_CAPABILITY_FLAGS, &parameter, &data32, &data_size);
    TEEIO_ASSERT(!LIBSPDM_STATUS_IS_ERROR(status));
    if(data32 & SPDM_GET_CAPABILITIES_RESPONSE_FLAGS_MEAS_CAP) {
        measurement_record_length = sizeof(measurement_record);
        status = spdm_send_receive_get_measurement (spdm_context, session_id, 0,
                                                    measurement_record,
                                                    &measurement_record_length);
        if (LIBSPDM_STATUS_IS_ERROR(status)) {
            TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "spdm_send_receive_get_measurement - %x\n", (uint32_t)status));
            return false;
        }

        TEEIO_DEBUG((TEEIO_DEBUG_INFO, "write file - %s\n", measurement_name));
        libspdm_write_output_file (measurement_name,
                                measurement_record, measurement_record_length);
    } else {
        TEEIO_DEBUG((TEEIO_DEBUG_INFO, "spdm measurement is not supported.\n"));
    }

    /* get cert_chain 1 ~ 7 */
    for (slot_id = 1; slot_id < SPDM_MAX_SLOT_COUNT; slot_id++) {
        cert_chain.cert_chain_size = sizeof(cert_chain.cert_chain);
        libspdm_zero_mem (cert_chain.cert_chain, sizeof(cert_chain.cert_chain));
        status = libspdm_get_certificate(
                    spdm_context, session_id, slot_id,
                    &cert_chain.cert_chain_size,
                    cert_chain.cert_chain);
        if (LIBSPDM_STATUS_IS_ERROR(status)) {
            TEEIO_DEBUG((TEEIO_DEBUG_INFO, "libspdm_get_certificate (slot=%d) - %x\n", slot_id, (uint32_t)status));
            cert_chain.cert_chain_size = 0;
        }
        cert_chain_name[18] = slot_id + '0';
        TEEIO_DEBUG((TEEIO_DEBUG_INFO, "write file - %s\n", cert_chain_name));
        libspdm_write_output_file (cert_chain_name,
                                   cert_chain.cert_chain,
                                   cert_chain.cert_chain_size);
    }

    return true;
}

bool spdm_stop(void *spdm_context, uint32_t session_id)
{
    /* stop session */
    libspdm_return_t status = libspdm_stop_session(spdm_context, session_id, 0);
    if (LIBSPDM_STATUS_IS_ERROR(status)) {
        TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "libspdm_stop_session - %x\n", (uint32_t)status));
        return false;
    }

    return true;
}

bool spdm_start_session(void *spdm_context, uint32_t *session_id)
{
    libspdm_return_t status = libspdm_start_session(
                spdm_context, false,
                NULL, 0,
                SPDM_CHALLENGE_REQUEST_NO_MEASUREMENT_SUMMARY_HASH,
                0,
                SPDM_KEY_EXCHANGE_REQUEST_SESSION_POLICY_TERMINATION_POLICY_RUNTIME_UPDATE,
                session_id,
                NULL, NULL);
    if (LIBSPDM_STATUS_IS_ERROR(status)) {
        TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "spdm_start_session: libspdm_start_session - %x\n", (uint32_t)status));
        return false;
    }

    return true;
}

bool spdm_start_psk_session(void *spdm_context, const void *psk_hint,
                            uint16_t psk_hint_size, uint32_t *session_id)
{
    libspdm_return_t status = libspdm_start_session(
                spdm_context, true,
                psk_hint, psk_hint_size,
                SPDM_KEY_EXCHANGE_REQUEST_NO_MEASUREMENT_SUMMARY_HASH,
                0,
                SPDM_KEY_EXCHANGE_REQUEST_SESSION_POLICY_TERMINATION_POLICY_RUNTIME_UPDATE,
                session_id,
                NULL, NULL);
    if (LIBSPDM_STATUS_IS_ERROR(status)) {
        TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "spdm_start_psk_session: libspdm_start_session - %x\n", (uint32_t)status));
        return false;
    }

    return true;
}

bool spdm_end_session(void *spdm_context, uint32_t session_id)
{
    return spdm_stop(spdm_context, session_id);
}

static void teeio_spdm_free_context(void *spdm_context)
{
    // each context has its own scratch buffer, m_scratch_buffer is the one of the last context
    teeio_spdm_app_context_t *app_context = teeio_spdm_get_app_context(spdm_context);
    if (app_context != NULL) {
        free(app_context->scratch_buffer);
        app_context->scratch_buffer = NULL;
    }
    if (spdm_context == m_spdm_context) {
        m_scratch_buffer = NULL;
        m_spdm_context = NULL;
    }
    free(spdm_context);
}

bool teeio_spdm_session_open(void **spdm_context, uint32_t *session_id)
{
    *session_id = 0;
    *spdm_context = spdm_client_init();
    if (*spdm_context == NULL) {
        TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "spdm_client_init failed.\n"));
        return false;
    }

    if (!spdm_connect(*spdm_context, session_id)) {
        TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "spdm_connect failed.\n"));
        teeio_spdm_session_close(spdm_context, session_id);
        return false;
    }

    return true;
}

void teeio_spdm_session_close(void **spdm_context, uint32_t *session_id)
{
    if (*spdm_context == NULL) {
        return;
    }

    if (*session_id != 0) {
        spdm_stop(*spdm_context, *session_id);
    }
    teeio_spdm_free_context(*spdm_context);
    *spdm_context = NULL;
    *session_id = 0;
}
