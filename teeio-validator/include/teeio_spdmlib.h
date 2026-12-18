/**
 *  Copyright Notice:
 *  Copyright 2023-2024 Intel. All rights reserved.
 *  License: BSD 3-Clause License.
 **/

#ifndef __TEEIO_SPDMLIB_H__
#define __TEEIO_SPDMLIB_H__

// spdmlib header file

/**
 * initialize pcie doe
*/
bool pcie_doe_init_request(uint8_t doe_discovery_version);

/**
 * trigger doe abort
*/
void trigger_doe_abort();

/**
 * check if doe error is asserted
*/
bool is_doe_error_asserted();

// DOE mailbox of one device: its configuration space and DOE Extended Capability
typedef struct {
    int cfg_space_fd;
    uint32_t doe_offset;
} teeio_doe_device_t;

/**
 * initialize spdm client for the device opened last by open_dev_port
*/
void *spdm_client_init(void);

/**
 * initialize spdm client for the device with the DOE mailbox at doe_offset
 * in the configuration space cfg_space_fd. All SPDM messages of the returned
 * context use this mailbox, so several devices can have a session at the same
 * time.
*/
void *spdm_client_init_with_doe(int cfg_space_fd, uint32_t doe_offset);

/**
 * configure the requested SPDM version
 */
void teeio_spdm_set_version(uint8_t spdm_version);

/**
 * apply the configured SPDM version to a client context
 */
bool teeio_spdm_apply_version_override(void *spdm_context);

/**
 * log the requested and negotiated SPDM versions
 */
void teeio_spdm_log_negotiated_version(void *spdm_context);

/**
 * check that the libspdm configuration and the crypto backend support a PQC algorithm
 */
bool teeio_spdm_is_pqc_asym_algo_supported(uint32_t pqc_asym_algo);
bool teeio_spdm_is_kem_alg_supported(uint32_t kem_alg);

/**
 * configure the PQC algorithms offered in SPDM conformance tests (0 = not offered)
 */
void teeio_spdm_set_pqc_algorithms(uint32_t pqc_asym_algo, uint32_t kem_alg);

/**
 * apply the configured PQC algorithms to a client context
 */
bool teeio_spdm_apply_pqc_algorithms(void *spdm_context);

/**
 * setup spdm connection
*/
bool spdm_connect (void *spdm_context, uint32_t *session_id);

/**
 * stop spdm connection
*/
bool spdm_stop(void *spdm_context, uint32_t session_id);

/**
 * Start a new certificate-based SPDM session using slot 0 on an existing
 * connection with the responder certificate already available in spdm_context.
 * Unlike spdm_connect(), this only starts the session; it does not retrieve
 * certificates or measurements, or write them to files. It can be used to
 * open an additional session without ending existing sessions.
*/
bool spdm_start_session(void *spdm_context, uint32_t *session_id);

/**
 * Start a new PSK-based SPDM session on an existing connection using the
 * supplied PSK hint and a preconfigured PSK.
 * Unlike spdm_connect(), this uses PSK authentication rather than a certificate
 * and does not retrieve certificates or measurements, or write them to files.
 * It can be used to open an additional session without ending existing sessions.
*/
bool spdm_start_psk_session(void *spdm_context, const void *psk_hint,
                            uint16_t psk_hint_size, uint32_t *session_id);

/**
 * End only the specified SPDM session by delegating to spdm_stop().
 * The existing connection and context remain available for other sessions.
 * This does not perform the session setup or certificate and measurement
 * retrieval performed by spdm_connect().
*/
bool spdm_end_session(void *spdm_context, uint32_t session_id);

/**
 * Initialize spdm client and connect to the device with a secured session.
 * On failure nothing is left allocated and *spdm_context is NULL.
 */
bool teeio_spdm_session_open(void **spdm_context, uint32_t *session_id);

/**
 * Stop the secured session and free the spdm context. Safe to call twice.
 */
void teeio_spdm_session_close(void **spdm_context, uint32_t *session_id);

libspdm_return_t device_doe_receive_message(
    void *spdm_context,
    size_t *response_size,
    void **response,
    uint64_t timeout);

libspdm_return_t device_doe_send_message(
    void *spdm_context,
    size_t request_size,
    const void *request,
    uint64_t timeout);

libspdm_return_t spdm_device_acquire_sender_buffer (
    void *context, void **msg_buf_ptr);

void spdm_device_release_sender_buffer (
    void *context, const void *msg_buf_ptr);

libspdm_return_t spdm_device_acquire_receiver_buffer (
    void *context, void **msg_buf_ptr);

void spdm_device_release_receiver_buffer (
    void *context, const void *msg_buf_ptr);

#define LIBSPDM_TRANSPORT_HEADER_SIZE 64
#define LIBSPDM_TRANSPORT_TAIL_SIZE 64

/* define common LIBSPDM_TRANSPORT_ADDITIONAL_SIZE. It should be the biggest one. */
#define LIBSPDM_TRANSPORT_ADDITIONAL_SIZE \
    (LIBSPDM_TRANSPORT_HEADER_SIZE + LIBSPDM_TRANSPORT_TAIL_SIZE)

#if LIBSPDM_TRANSPORT_ADDITIONAL_SIZE < LIBSPDM_NONE_TRANSPORT_ADDITIONAL_SIZE
#error LIBSPDM_TRANSPORT_ADDITIONAL_SIZE is smaller than the required size in NONE
#endif
#if LIBSPDM_TRANSPORT_ADDITIONAL_SIZE < LIBSPDM_TCP_TRANSPORT_ADDITIONAL_SIZE
#error LIBSPDM_TRANSPORT_ADDITIONAL_SIZE is smaller than the required size in TCP
#endif
#if LIBSPDM_TRANSPORT_ADDITIONAL_SIZE < LIBSPDM_PCI_DOE_TRANSPORT_ADDITIONAL_SIZE
#error LIBSPDM_TRANSPORT_ADDITIONAL_SIZE is smaller than the required size in PCI_DOE
#endif
#if LIBSPDM_TRANSPORT_ADDITIONAL_SIZE < LIBSPDM_MCTP_TRANSPORT_ADDITIONAL_SIZE
#error LIBSPDM_TRANSPORT_ADDITIONAL_SIZE is smaller than the required size in MCTP
#endif

#ifndef LIBSPDM_SENDER_BUFFER_SIZE
#define LIBSPDM_SENDER_BUFFER_SIZE (0x1100 + \
                                    LIBSPDM_TRANSPORT_ADDITIONAL_SIZE)
#endif
#ifndef LIBSPDM_RECEIVER_BUFFER_SIZE
#define LIBSPDM_RECEIVER_BUFFER_SIZE (0x1200 + \
                                      LIBSPDM_TRANSPORT_ADDITIONAL_SIZE)
#endif

/* Maximum size of a large SPDM message.
 * If chunk is unsupported, it must be same as DATA_TRANSFER_SIZE.
 * If chunk is supported, it must be larger than DATA_TRANSFER_SIZE.
 * It matches MaxSPDMmsgSize in SPDM specification. */
#ifndef LIBSPDM_MAX_SPDM_MSG_SIZE
#define LIBSPDM_MAX_SPDM_MSG_SIZE 0x1900
#endif

/* Largest receiver buffer registered with libspdm. The shared DOE buffer is
 * sized from it. The SPDM conformance tests do not request CHUNK_CAP, so the
 * responder requires DataTransferSize to equal MaxSPDMmsgSize. It also covers
 * the largest PQC messages without chunking. */
#define LIBSPDM_MAX_RECEIVER_BUFFER_SIZE \
    (LIBSPDM_MAX_SPDM_MSG_SIZE + LIBSPDM_TRANSPORT_ADDITIONAL_SIZE)

#endif
