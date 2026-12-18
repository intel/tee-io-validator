/**
 *  Copyright Notice:
 *  Copyright 2023-2024 Intel. All rights reserved.
 *  License: BSD 3-Clause License.
 **/

#include "teeio_validator.h"
#include "teeio_spdmlib.h"
#include "pcap.h"

/* PCI Express - begin */
#define PCI_EXPRESS_EXTENDED_CAPABILITY_DOE_ID 0x002E
#define PCI_EXPRESS_EXTENDED_CAPABILITY_DOE_VER1 0x1

#define PCI_EXPRESS_REG_DOE_CAPABILITIES_OFFSET 0x04
#define   PCI_EXPRESS_REG_DOE_CAPABILITIES_DOE_INT_SUPPORT 0x00000001
#define PCI_EXPRESS_REG_DOE_CONTROL_OFFSET 0x08
#define   PCI_EXPRESS_REG_DOE_CONTROL_DOE_ABORT 0x00000001
#define   PCI_EXPRESS_REG_DOE_CONTROL_DOE_INT_EN 0x00000002
#define   PCI_EXPRESS_REG_DOE_CONTROL_DOE_GO 0x80000000
#define PCI_EXPRESS_REG_DOE_STATUS_OFFSET 0x0C
#define   PCI_EXPRESS_REG_DOE_STATUS_DOE_BUSY 0x00000001
#define   PCI_EXPRESS_REG_DOE_STATUS_DOE_INT_STS 0x00000002
#define   PCI_EXPRESS_REG_DOE_STATUS_DOE_ERROR 0x00000004
#define   PCI_EXPRESS_REG_DOE_STATUS_DOE_READY 0x80000000
#define PCI_EXPRESS_REG_DOE_WRITE_DATA_MAILBOX_OFFSET 0x10
#define PCI_EXPRESS_REG_DOE_READ_DATA_MAILBOX_OFFSET 0x14

#define PCI_EXPRESS_DOE_MAILBOX_TIMEOUT 300000000   // 30 second, enough for debug device to respond
/* PCI Express - end */

extern int m_dev_fp;
extern uint32_t g_doe_extended_offset;
extern bool g_doe_log;
void *m_pci_doe_context;

// The must supported pci_doe_data_object_type for TEEIO-Validator
uint8_t m_pci_doe_data_object_type[] = {
    PCI_DOE_DATA_OBJECT_TYPE_DOE_DISCOVERY,
    PCI_DOE_DATA_OBJECT_TYPE_SPDM,
    PCI_DOE_DATA_OBJECT_TYPE_SECURED_SPDM
};


bool m_send_receive_buffer_acquired = false;
uint8_t m_send_receive_buffer[LIBSPDM_MAX_RECEIVER_BUFFER_SIZE];
size_t m_send_receive_buffer_size;

#define TEEIO_DOE_DEBUG(expression) \
    do {                            \
        if(g_doe_log) {             \
          TEEIO_DEBUG(expression);  \
        }                           \
    } while (false)

// more info please check file - new_cambria_core_regs_RWF_FM85.doc.xml
void check_pcie_advance_error()
{
    return;
}

/**
 * Return the DOE mailbox used by spdm_context. A context which is not bound
 * to a device (see spdm_client_init_with_doe) and DOE discovery (spdm_context
 * is NULL) use the device opened last by open_dev_port.
 */
static const teeio_doe_device_t *get_doe_device(void *spdm_context, teeio_doe_device_t *default_device)
{
    libspdm_data_parameter_t parameter;
    void *app_context_data = NULL;
    size_t data_size = sizeof(app_context_data);

    if (spdm_context != NULL) {
        libspdm_zero_mem(&parameter, sizeof(parameter));
        parameter.location = LIBSPDM_DATA_LOCATION_LOCAL;
        if (!LIBSPDM_STATUS_IS_ERROR(libspdm_get_data(spdm_context, LIBSPDM_DATA_APP_CONTEXT_DATA,
                                                      &parameter, &app_context_data, &data_size)) &&
            app_context_data != NULL) {
            return (const teeio_doe_device_t *)app_context_data;
        }
    }

    default_device->cfg_space_fd = m_dev_fp;
    default_device->doe_offset = g_doe_extended_offset;
    return default_device;
}

uint32_t device_pci_doe_control_read_32 (const teeio_doe_device_t *device)
{
    TEEIO_ASSERT(device->doe_offset != 0);
    return device_pci_read_32 (device->doe_offset + PCI_EXPRESS_REG_DOE_CONTROL_OFFSET, device->cfg_space_fd);
}

void device_pci_doe_control_write_32 (const teeio_doe_device_t *device, uint32_t data)
{
    TEEIO_ASSERT(device->doe_offset != 0);
    device_pci_write_32 (device->doe_offset + PCI_EXPRESS_REG_DOE_CONTROL_OFFSET, data, device->cfg_space_fd);
}

uint32_t device_pci_doe_status_read_32 (const teeio_doe_device_t *device)
{
    TEEIO_ASSERT(device->doe_offset != 0);
    return device_pci_read_32 (device->doe_offset + PCI_EXPRESS_REG_DOE_STATUS_OFFSET, device->cfg_space_fd);
}

void device_pci_doe_write_mailbox_write_32 (const teeio_doe_device_t *device, uint32_t data)
{
    TEEIO_ASSERT(device->doe_offset != 0);
    device_pci_write_32 (device->doe_offset + PCI_EXPRESS_REG_DOE_WRITE_DATA_MAILBOX_OFFSET, data, device->cfg_space_fd);
}

uint32_t device_pci_doe_read_mailbox_read_32 (const teeio_doe_device_t *device)
{
    TEEIO_ASSERT(device->doe_offset != 0);
    return device_pci_read_32 (device->doe_offset + PCI_EXPRESS_REG_DOE_READ_DATA_MAILBOX_OFFSET, device->cfg_space_fd);
}

void device_pci_doe_read_mailbox_write_32 (const teeio_doe_device_t *device, uint32_t data)
{
    TEEIO_ASSERT(device->doe_offset != 0);
    device_pci_write_32 (device->doe_offset + PCI_EXPRESS_REG_DOE_READ_DATA_MAILBOX_OFFSET, data, device->cfg_space_fd);
}

static bool device_is_doe_error_asserted(const teeio_doe_device_t *device){
    uint32_t doe_status = device_pci_doe_status_read_32 (device);
    if ((doe_status & PCI_EXPRESS_REG_DOE_STATUS_DOE_ERROR) != 0){
        return true;
    }else{
        return false;
    }
}

bool is_doe_error_asserted(){
    teeio_doe_device_t default_device;
    return device_is_doe_error_asserted(get_doe_device(NULL, &default_device));
}

bool is_doe_busy_asserted(const teeio_doe_device_t *device){
    uint32_t doe_status = device_pci_doe_status_read_32 (device);
    if ((doe_status & PCI_EXPRESS_REG_DOE_STATUS_DOE_BUSY) != 0){
        return true;
    }else{
        return false;
    }
}

bool is_doe_data_object_ready_asserted(const teeio_doe_device_t *device){
    uint32_t doe_status = device_pci_doe_status_read_32 (device);
    if ((doe_status & PCI_EXPRESS_REG_DOE_STATUS_DOE_READY) != 0){
        return true;
    }else{
        return false;
    }
}

static void device_trigger_doe_abort(const teeio_doe_device_t *device){
    uint32_t doe_control = device_pci_doe_control_read_32 (device);
    doe_control |= PCI_EXPRESS_REG_DOE_CONTROL_DOE_ABORT;
    doe_control &= ~PCI_EXPRESS_REG_DOE_CONTROL_DOE_GO;
    device_pci_doe_control_write_32 (device, doe_control);
}

void trigger_doe_abort(){
    teeio_doe_device_t default_device;
    device_trigger_doe_abort(get_doe_device(NULL, &default_device));
}

void trigger_doe_go(const teeio_doe_device_t *device){
    uint32_t doe_control = device_pci_doe_control_read_32 (device);
    doe_control &= ~PCI_EXPRESS_REG_DOE_CONTROL_DOE_ABORT;
    doe_control |= PCI_EXPRESS_REG_DOE_CONTROL_DOE_GO;
    device_pci_doe_control_write_32 (device, doe_control);
}

libspdm_return_t device_doe_send_message(
    void *spdm_context,
    size_t request_size,
    const void *request,
    uint64_t timeout)
{
    libspdm_return_t status;
    uint32_t index;
    uint64_t delay;
    uint32_t data_object_count;
    uint32_t *data_object_buffer;
    teeio_doe_device_t default_device;
    const teeio_doe_device_t *device = get_doe_device(spdm_context, &default_device);

    check_pcie_advance_error();

    TEEIO_DOE_DEBUG ((TEEIO_DEBUG_INFO, "[device_doe_send_message] Start ... \n"));
    TEEIO_DOE_DEBUG ((TEEIO_DEBUG_INFO, "[device_doe_send_message] RequestSize = 0x%x \n", request_size));

    if (request == NULL) {
        return LIBSPDM_STATUS_INVALID_PARAMETER;
    }

    if (request_size == 0) {
        return LIBSPDM_STATUS_INVALID_PARAMETER;
    }

    TEEIO_ASSERT((request_size & 3) == 0);
    data_object_count = (uint32_t)(request_size / sizeof(uint32_t));
    data_object_buffer = (uint32_t *)(uintptr_t)request; // cast discards ‘const’ qualifier from pointer target type

    TEEIO_DOE_DEBUG ((TEEIO_DEBUG_INFO, "[device_doe_send_message] Start ... \n"));

    if (timeout == 0) {
      timeout = PCI_EXPRESS_DOE_MAILBOX_TIMEOUT;
    }

    delay = timeout / 30 + 1;

    if (device_is_doe_error_asserted(device)) {
        TEEIO_DEBUG ((TEEIO_DEBUG_ERROR, "[device_doe_send_message] 'DOE Error' bit is set before sending message. Clear error bit and wait 1 second.\n"));
        /* Write 1b to the DOE Abort bit and wait 1 second. */
        device_trigger_doe_abort(device);
        libspdm_sleep(1000*1000);
    }

    do {
        /* Check the DOE Busy bit is Clear to ensure that the DOE instance is ready to receive a DOE request. */
        if (!is_doe_busy_asserted(device)) {
            /* Write the entire data object a DWORD at a time via the DOE Write Data Mailbox register. */
            TEEIO_DOE_DEBUG ((TEEIO_DEBUG_INFO, "[device_doe_send_message] 'DOE Busy' bit is cleared. Start writing Mailbox ...\n"));
            TEEIO_DOE_DEBUG ((TEEIO_DEBUG_VERBOSE, "Requester: \n"));
            for (index = 0; index < data_object_count; index++) { 
                device_pci_doe_write_mailbox_write_32 (device, data_object_buffer[index]);
                TEEIO_DOE_DEBUG((TEEIO_DEBUG_VERBOSE, "mailbox: 0x%08x\n", data_object_buffer[index]));
                TEEIO_DOE_DEBUG ((TEEIO_DEBUG_VERBOSE,"%02x %02x %02x %02x \n", *((uint8_t*)(data_object_buffer + index) + 0),
                                                            *((uint8_t*)(data_object_buffer + index) + 1),
                                                            *((uint8_t*)(data_object_buffer + index) + 2),
                                                            *((uint8_t*)(data_object_buffer + index) + 3)));
            }
            TEEIO_DOE_DEBUG ((TEEIO_DEBUG_VERBOSE,"\n"));

            /* Write 1b to the DOE Go bit. */
            TEEIO_DOE_DEBUG ((TEEIO_DEBUG_INFO, "[device_doe_send_message] Set 'DOE Go' bit, the instance start consuming the data object.\n"));
            trigger_doe_go(device);

            break;
        } else {
            /* Stall for 30 microseconds. */
            TEEIO_DOE_DEBUG ((TEEIO_DEBUG_INFO, "[device_doe_send_message] 'DOE Busy' bit is not cleared! Waiting ...\n"));
            if(device_is_doe_error_asserted(device)){
                TEEIO_DEBUG ((TEEIO_DEBUG_ERROR, "[device_doe_send_message] DOE error is found. Exiting!\n"));
                break;
            }
            libspdm_sleep (30 * 1000);
            delay--;
        }
    } while (delay != 0);

    if (delay == 0) {
        status = LIBSPDM_STATUS_SEND_FAIL;
    } else {
        /* check ERROR bit again */
        if (device_is_doe_error_asserted(device)) {
            status = LIBSPDM_STATUS_SEND_FAIL;
            TEEIO_DEBUG ((TEEIO_DEBUG_ERROR, "[device_doe_send_message] 'DOE Error' bit is set. Send failedl. Clear error bit and wait 1 second.\n"));
            /* Write 1b to the DOE Abort bit and wait 1 second. */
            device_trigger_doe_abort(device);
            libspdm_sleep(1000*1000);
        } else {
            append_pcap_packet_data(NULL, 0, (const void *)request, request_size);
            status = LIBSPDM_STATUS_SUCCESS;
        }
    }

    check_pcie_advance_error();

    return status;
}


libspdm_return_t device_doe_receive_message(
    void *spdm_context,
    size_t *response_size,
    void **response,
    uint64_t timeout)
{
    libspdm_return_t status;
    uint32_t data_object_count;
    uint32_t *data_object_buffer;
    uint32_t index;
    pci_doe_data_object_header_t *data_object_header;
    uint64_t delay;
    teeio_doe_device_t default_device;
    const teeio_doe_device_t *device = get_doe_device(spdm_context, &default_device);

    check_pcie_advance_error();

    TEEIO_DOE_DEBUG ((TEEIO_DEBUG_INFO, "[device_doe_receive_message] Start ... \n"));
    TEEIO_DOE_DEBUG ((TEEIO_DEBUG_INFO, "[device_doe_receive_message] Response_size = 0x%x \n", *response_size));

    if (*response == NULL) {
        return LIBSPDM_STATUS_INVALID_PARAMETER;
    }

    if (response_size == NULL) {
        return LIBSPDM_STATUS_INVALID_PARAMETER;
    }

    if (timeout == 0) {
        timeout = PCI_EXPRESS_DOE_MAILBOX_TIMEOUT;
    }

    //delay = timeout / 30 + 1;
    delay = 0x1000000 / 30 + 1; //make sure debug device have enough time to write to mailbox

    data_object_buffer = (uint32_t *)*response;
    data_object_header = (pci_doe_data_object_header_t *)*response;
    if (*response_size < sizeof (pci_doe_data_object_header_t)) {
        *response_size = sizeof (pci_doe_data_object_header_t);
        return LIBSPDM_STATUS_BUFFER_TOO_SMALL;
    }

    /* check error bit */
    if (device_is_doe_error_asserted(device)) {
        TEEIO_DEBUG ((TEEIO_DEBUG_ERROR, "[device_doe_receive_message] 'DOE Error' bit is set before receiving. Clear error bit and wait 1 second.\n"));
        /* Write 1b to the DOE Abort bit and wait 1 second. */
        device_trigger_doe_abort(device);
        libspdm_sleep(1000*1000);
    }

    do {
        /* Poll the Data Object Ready bit. */
        if (is_doe_data_object_ready_asserted(device)) {
            TEEIO_DOE_DEBUG ((TEEIO_DEBUG_INFO, "[device_doe_receive_message] 'Data Object Ready' bit is set. Start reading Mailbox ...\n"));
            TEEIO_DOE_DEBUG ((TEEIO_DEBUG_INFO,"Responder: \n"));
            /* Get DataObjectHeader1. */
            data_object_buffer[0] = device_pci_doe_read_mailbox_read_32 (device);
            /* Write to the DOE Read Data Mailbox to indicate a successful read. */
            device_pci_doe_read_mailbox_write_32 (device, data_object_buffer[0]);
            /* Get DataObjectHeader2. */
            data_object_buffer[1] = device_pci_doe_read_mailbox_read_32 (device);
            /* Write to the DOE Read Data Mailbox to indicate a successful read. */
            device_pci_doe_read_mailbox_write_32 (device, data_object_buffer[1]);
            data_object_count = data_object_header->length;
            if (data_object_count == 0) {
                data_object_count = 0x40000;
            }
            TEEIO_DOE_DEBUG ((TEEIO_DEBUG_INFO, "[device_doe_receive_message] data_object_count = 0x%x\n", data_object_count));

            TEEIO_DOE_DEBUG ((TEEIO_DEBUG_INFO,"%02x %02x %02x %02x \n", *((uint8_t*)(data_object_buffer + 0) + 0),
                                                            *((uint8_t*)(data_object_buffer + 0) + 1),
                                                            *((uint8_t*)(data_object_buffer + 0) + 2),
                                                            *((uint8_t*)(data_object_buffer + 0) + 3)));
            TEEIO_DOE_DEBUG ((TEEIO_DEBUG_INFO,"%02x %02x %02x %02x \n", *((uint8_t*)(data_object_buffer + 1) + 0),
                                                            *((uint8_t*)(data_object_buffer + 1) + 1),
                                                            *((uint8_t*)(data_object_buffer + 1) + 2),
                                                            *((uint8_t*)(data_object_buffer + 1) + 3)));

            if (data_object_count * sizeof(uint32_t) > *response_size) {
                *response_size = data_object_count * sizeof(uint32_t);  
                return LIBSPDM_STATUS_BUFFER_TOO_SMALL;
            }
            *response_size = data_object_count * sizeof(uint32_t);

            for (index = sizeof (pci_doe_data_object_header_t) / sizeof(uint32_t); index < data_object_count; index++) {
                /* Read data from the DOE Read Data Mailbox and save it. */
                data_object_buffer[index] = device_pci_doe_read_mailbox_read_32 (device);
                /* Write to the DOE Read Data Mailbox to indicate a successful read. */
                device_pci_doe_read_mailbox_write_32 (device, data_object_buffer[index]);
                TEEIO_DOE_DEBUG ((TEEIO_DEBUG_INFO,"%02x %02x %02x %02x \n", *((uint8_t*)(data_object_buffer + index) + 0),
                                                            *((uint8_t*)(data_object_buffer + index) + 1),
                                                            *((uint8_t*)(data_object_buffer + index) + 2),
                                                            *((uint8_t*)(data_object_buffer + index) + 3)));
            }
            TEEIO_DOE_DEBUG ((TEEIO_DEBUG_INFO,"\n"));

            break;
        } else {
            /* Stall for 30 microseconds.. */
            TEEIO_DOE_DEBUG ((TEEIO_DEBUG_INFO, "[device_doe_receive_message] 'Data Object Ready' bit is not set! Waiting ...\n"));
            if(device_is_doe_error_asserted(device)){
                TEEIO_DEBUG ((TEEIO_DEBUG_ERROR, "[device_doe_receive_message] 'DOE Error' bit is set. Quit the reading loop\n"));
                break;
            }
            libspdm_sleep (30 * 1000);
            delay--;
        }
    } while (delay != 0);

    if (delay == 0) {
        status = LIBSPDM_STATUS_RECEIVE_FAIL;
    } else {
        /* check ERROR bit again */
        if (device_is_doe_error_asserted(device)) {
            status = LIBSPDM_STATUS_RECEIVE_FAIL;
            TEEIO_DEBUG ((TEEIO_DEBUG_ERROR, "[device_doe_receive_message] 'DOE Error' bit is set. Receive failed. Clear error bit and wait 1 second.\n"));
            /* Write 1b to the DOE Abort bit and wait 1 second. */
            device_trigger_doe_abort(device);
            libspdm_sleep(1000*1000);
        } else {
            append_pcap_packet_data(NULL, 0, (const void *)*response, *response_size);
            status = LIBSPDM_STATUS_SUCCESS;
        }
    }

    check_pcie_advance_error();

    return status;
}

libspdm_return_t spdm_device_acquire_sender_buffer (
    void *context, void **msg_buf_ptr)
{
    TEEIO_ASSERT (!m_send_receive_buffer_acquired);
    *msg_buf_ptr = m_send_receive_buffer;
    libspdm_zero_mem (m_send_receive_buffer, sizeof(m_send_receive_buffer));
    m_send_receive_buffer_acquired = true;
    return LIBSPDM_STATUS_SUCCESS;
}

void spdm_device_release_sender_buffer (
    void *context, const void *msg_buf_ptr)
{
    TEEIO_ASSERT (m_send_receive_buffer_acquired);
    TEEIO_ASSERT (msg_buf_ptr == m_send_receive_buffer);
    m_send_receive_buffer_acquired = false;
    return;
}

libspdm_return_t spdm_device_acquire_receiver_buffer (
    void *context, void **msg_buf_ptr)
{
    TEEIO_ASSERT (!m_send_receive_buffer_acquired);
    *msg_buf_ptr = m_send_receive_buffer;
    libspdm_zero_mem (m_send_receive_buffer, sizeof(m_send_receive_buffer));
    m_send_receive_buffer_acquired = true;
    return LIBSPDM_STATUS_SUCCESS;
}

void spdm_device_release_receiver_buffer (
    void *context, const void *msg_buf_ptr)
{
    TEEIO_ASSERT (m_send_receive_buffer_acquired);
    TEEIO_ASSERT (msg_buf_ptr == m_send_receive_buffer);
    m_send_receive_buffer_acquired = false;
    return;
}

/**
 * Send and receive an DOE message
 *
 * @param request                       the PCI DOE request message, start from pci_doe_data_object_header_t.
 * @param request_size                  size in bytes of request.
 * @param response                      the PCI DOE response message, start from pci_doe_data_object_header_t.
 * @param response_size                 size in bytes of response.
 *
 * @retval LIBSPDM_STATUS_SUCCESS               The request is sent and response is received.
 * @return ERROR                        The response is not received correctly.
 **/
libspdm_return_t pci_doe_send_receive_data(const void *pci_doe_context,
                                        size_t request_size, const void *request,
                                        size_t *response_size, void *response)
{
    libspdm_return_t status;

    status = device_doe_send_message (NULL, request_size, request, 0);
    if (LIBSPDM_STATUS_IS_ERROR(status)) {
        return status;
    }
    status = device_doe_receive_message (NULL, response_size, &response, 0);
    if (LIBSPDM_STATUS_IS_ERROR(status)) {
        return status;
    }
    return LIBSPDM_STATUS_SUCCESS;
}

bool pcie_doe_init_request(uint8_t doe_discovery_version)
{
    pci_doe_data_object_protocol_t data_object_protocol[6];
    size_t data_object_protocol_size;
    libspdm_return_t status;
    uint32_t index;

    data_object_protocol_size = sizeof(data_object_protocol);
    status =
        pci_doe_discovery (m_pci_doe_context, data_object_protocol, &data_object_protocol_size, doe_discovery_version);
    if (LIBSPDM_STATUS_IS_ERROR(status)) {
        return false;
    }

    for (index = 0; index < data_object_protocol_size/sizeof(pci_doe_data_object_protocol_t); index++) {
        TEEIO_DOE_DEBUG((TEEIO_DEBUG_INFO, "DOE(0x%x) VendorId-0x%04x, DataObjectType-0x%02x\n",
                        index, data_object_protocol[index].vendor_id,
                        data_object_protocol[index].data_object_type));
    }

    bool found = false;
    for(int i = 0; i < sizeof(m_pci_doe_data_object_type); i++) {
        found = false;
        for (index = 0; index < data_object_protocol_size/sizeof(pci_doe_data_object_protocol_t); index++) {
            if(data_object_protocol[index].data_object_type == m_pci_doe_data_object_type[i]) {
                found = true; break;
            }
        }
        if(!found) {
            TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "PCI DOE DataObjectType(0x%02x) is not found.\n", m_pci_doe_data_object_type[i]));
            break;
        }
    }

    return found;
}
