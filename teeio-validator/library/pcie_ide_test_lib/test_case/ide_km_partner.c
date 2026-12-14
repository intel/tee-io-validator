/**
 *  Copyright Notice:
 *  Copyright 2026 Intel. All rights reserved.
 *  License: BSD 3-Clause License.
 **/

#include <stdlib.h>
#include <string.h>

#include "hal/base.h"
#include "hal/library/debuglib.h"

#include "hal/library/memlib.h"
#include "library/spdm_transport_pcidoe_lib.h"
#include "library/pci_ide_km_requester_lib.h"
#include "library/spdm_crypt_lib.h"
#include "ide_test.h"
#include "helperlib.h"
#include "teeio_debug.h"
#include "pcie_ide_lib.h"
#include "pcie_ide_test_lib.h"
#include "pcie_ide_test_internal.h"

/**
 * The stream partner is the other end of the IDE stream of the device under
 * test (lower_port). It is upper_port:
 * - direct/switch: the rootport. Keys and key sets are set in its KCBar.
 * - peer2peer: an endpoint. Keys and key sets are set with IDE_KM in its own
 *   SPDM session (partner_spdm_doe) at its own port_index (partner_port_index).
 *   The rootport is not an end of the stream and is not touched.
 */

extern bool g_teeio_fixed_key;
extern const char *k_set_names[];
extern const char *direction_names[];
extern const char *substream_names[];

static const uint8_t m_k_sets[] = {PCI_IDE_KM_KEY_SET_K0, PCI_IDE_KM_KEY_SET_K1};
static const uint8_t m_directions[] = {PCI_IDE_KM_KEY_DIRECTION_RX, PCI_IDE_KM_KEY_DIRECTION_TX};
static const uint8_t m_substreams[] = {PCI_IDE_KM_KEY_SUB_STREAM_PR, PCI_IDE_KM_KEY_SUB_STREAM_NPR, PCI_IDE_KM_KEY_SUB_STREAM_CPL};

bool pcie_ide_is_p2p(pcie_ide_test_group_context_t *group_context)
{
  return group_context->common.top->connection == IDE_TEST_CONNECT_P2P;
}

// program the key of the DUT's sub-stream (ks|direction|substream) in the partner
bool pcie_ide_partner_key_prog(pcie_ide_test_group_context_t *group_context,
                               uint8_t ks, uint8_t direction, uint8_t substream,
                               pci_ide_km_aes_256_gcm_key_buffer_t *key_buffer)
{
  TEEIO_ASSERT(ks < PCIE_IDE_STREAM_KS_NUM);
  TEEIO_ASSERT(direction < PCIE_IDE_STREAM_DIRECTION_NUM);
  TEEIO_ASSERT(substream < PCIE_IDE_SUB_STREAM_NUM);

  if(!pcie_ide_is_p2p(group_context)) {
    INTEL_KEYP_KEY_SLOT keys = {0};
    INTEL_KEYP_IV_SLOT iv = {0};
    iv.bytes[0] = PCIE_IDE_IV_INIT_VALUE;

    // cfg_rootport_ide_keys takes the device side direction
    pcie_construct_rp_keys(key_buffer->key, sizeof(key_buffer->key), keys.bytes, sizeof(keys.bytes));
    uint8_t slot_id = group_context->k_set.slot_id[direction][substream];
    cfg_rootport_ide_keys((INTEL_KEYP_ROOT_COMPLEX_KCBAR *)group_context->common.upper_port.mapped_kcbar_addr,
                          group_context->rp_stream_index, direction, ks, substream, slot_id, &keys, &iv);
    TEEIO_DEBUG((TEEIO_DEBUG_INFO, "rp key_prog %s|%s|%s - @key/iv slot[%02x]\n", k_set_names[ks], direction_names[direction], substream_names[substream], slot_id));
    pcie_dump_key_iv_in_rp(direction == PCIE_IDE_STREAM_RX ? "TX" : "RX", (uint8_t *)keys.bytes, sizeof(keys.bytes), (uint8_t *)iv.bytes, sizeof(iv.bytes));
    return true;
  }

  // The partner receives what the DUT transmits: its RX key is the TX key of the DUT and vice versa.
  uint8_t partner_direction = direction == PCIE_IDE_STREAM_RX ? PCIE_IDE_STREAM_TX : PCIE_IDE_STREAM_RX;
  uint8_t kp_ack_status = 0;
  spdm_doe_context_t *spdm_doe = &group_context->partner_spdm_doe;

  libspdm_return_t status = pci_ide_km_key_prog(spdm_doe->doe_context, spdm_doe->spdm_context, &spdm_doe->session_id,
                                                group_context->stream_id,
                                                m_k_sets[ks] | m_directions[partner_direction] | m_substreams[substream],
                                                group_context->partner_port_index,
                                                key_buffer, &kp_ack_status);
  if(LIBSPDM_STATUS_IS_ERROR(status)) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "partner pci_ide_km_key_prog failed with status=0x%x\n", status));
    return false;
  }

  TEEIO_DEBUG((TEEIO_DEBUG_INFO, "partner key_prog %s|%s|%s - sts=%02x\n", k_set_names[ks], direction_names[partner_direction], substream_names[substream], kp_ack_status));
  if(kp_ack_status != PCI_IDE_KM_KP_ACK_STATUS_SUCCESS) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "partner pci_ide_km_key_prog failed with kp_ack_status=0x%x\n", kp_ack_status));
    return false;
  }

  return true;
}

void pcie_ide_partner_prime_key_set(pcie_ide_test_group_context_t *group_context, uint8_t direction, uint8_t ks)
{
  // An endpoint has no prime step. The key set is ready after KEY_PROG.
  if(pcie_ide_is_p2p(group_context)) {
    return;
  }

  prime_rp_ide_key_set((INTEL_KEYP_ROOT_COMPLEX_KCBAR *)group_context->common.upper_port.mapped_kcbar_addr,
                       group_context->rp_stream_index, direction, ks);
}

// The partner starts to use @ks. It is called after K_SET_GO RX of the DUT and before K_SET_GO TX of the DUT.
bool pcie_ide_partner_key_set_go(pcie_ide_test_group_context_t *group_context, uint8_t ks)
{
  if(!pcie_ide_is_p2p(group_context)) {
    set_rp_ide_key_set_select((INTEL_KEYP_ROOT_COMPLEX_KCBAR *)group_context->common.upper_port.mapped_kcbar_addr,
                              group_context->rp_stream_index, ks);
    return true;
  }

  // RX before TX, so the partner can receive before it sends with the new key set
  spdm_doe_context_t *spdm_doe = &group_context->partner_spdm_doe;
  for(int direction = PCIE_IDE_STREAM_RX; direction < PCIE_IDE_STREAM_DIRECTION_NUM; direction++) {
    for(int substream = PCIE_IDE_SUB_STREAM_PR; substream < PCIE_IDE_SUB_STREAM_NUM; substream++) {
      TEEIO_DEBUG((TEEIO_DEBUG_INFO, "partner KSetGo %s|%s|%s\n", k_set_names[ks], direction_names[direction], substream_names[substream]));
      libspdm_return_t status = ide_km_key_set_go(spdm_doe->doe_context, spdm_doe->spdm_context, &spdm_doe->session_id,
                                                  group_context->stream_id,
                                                  m_k_sets[ks] | m_directions[direction] | m_substreams[substream],
                                                  group_context->partner_port_index);
      if(LIBSPDM_STATUS_IS_ERROR(status)) {
        TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "partner KSetGo %s|%s|%s failed with 0x%x\n", k_set_names[ks], direction_names[direction], substream_names[substream], status));
        return false;
      }
    }
  }

  return true;
}

bool pcie_ide_partner_key_set_stop(pcie_ide_test_group_context_t *group_context, uint8_t ks)
{
  // The rootport has no K_SET_STOP. Its stream is disabled in pcie_ide_partner_enable_stream.
  if(!pcie_ide_is_p2p(group_context)) {
    return true;
  }

  spdm_doe_context_t *spdm_doe = &group_context->partner_spdm_doe;
  return pcie_ide_key_set_stop_all(spdm_doe->doe_context, spdm_doe->spdm_context, &spdm_doe->session_id,
                                   group_context->stream_id, ks, group_context->partner_port_index);
}

void pcie_ide_partner_enable_stream(pcie_ide_test_group_context_t *group_context, TEST_IDE_TYPE ide_type, bool enable)
{
  ide_common_test_port_context_t *upper_port = &group_context->common.upper_port;

  if(pcie_ide_is_p2p(group_context)) {
    enable_ide_stream_in_ecap(upper_port->cfg_space_fd, upper_port->ecap_offset, ide_type, upper_port->ide_id, enable);
    return;
  }

  enable_rootport_ide_stream(upper_port->cfg_space_fd, upper_port->ecap_offset, ide_type, upper_port->ide_id,
                             upper_port->mapped_kcbar_addr, group_context->rp_stream_index, enable);
}

void pcie_ide_dump_partner_registers(pcie_ide_test_group_context_t *group_context, TEST_IDE_TYPE ide_type)
{
  ide_common_test_port_context_t *upper_port = &group_context->common.upper_port;

  if(pcie_ide_is_p2p(group_context)) {
    TEEIO_PRINT(("Print partner device registers.\n"));
    dump_dev_registers(upper_port->cfg_space_fd, upper_port->ide_id, upper_port->ecap_offset, ide_type);
    return;
  }

  TEEIO_PRINT(("Print host registers.\n"));
  dump_rootport_registers(upper_port->mapped_kcbar_addr, group_context->rp_stream_index,
                          upper_port->cfg_space_fd, upper_port->ide_id, upper_port->ecap_offset, ide_type);
}

static void p2p_generate_key(uint8_t direction, pci_ide_km_aes_256_gcm_key_buffer_t *key_buffer)
{
  if(!g_teeio_fixed_key) {
    bool result = libspdm_get_random_number(sizeof(key_buffer->key), (void *)key_buffer->key);
    TEEIO_ASSERT(result);
  } else {
    memset(key_buffer->key,
           direction == PCIE_IDE_STREAM_RX ? TEEIO_TEST_FIXED_RX_KEY_BYTE_VALUE : TEEIO_TEST_FIXED_TX_KEY_BYTE_VALUE,
           sizeof(key_buffer->key));
  }

  key_buffer->iv[0] = 0;
  key_buffer->iv[1] = PCIE_IDE_IV_INIT_VALUE;
}

// program the same key in the DUT (ks|direction|substream) and in the partner (opposite direction)
static bool p2p_key_prog(pcie_ide_test_group_context_t *group_context, uint8_t ks, uint8_t direction, uint8_t substream)
{
  pci_ide_km_aes_256_gcm_key_buffer_t key_buffer;
  uint8_t kp_ack_status = 0;
  spdm_doe_context_t *spdm_doe = &group_context->spdm_doe;

  p2p_generate_key(direction, &key_buffer);

  libspdm_return_t status = pci_ide_km_key_prog(spdm_doe->doe_context, spdm_doe->spdm_context, &spdm_doe->session_id,
                                                group_context->stream_id,
                                                m_k_sets[ks] | m_directions[direction] | m_substreams[substream],
                                                group_context->common.lower_port.port->port_index,
                                                &key_buffer, &kp_ack_status);
  if(LIBSPDM_STATUS_IS_ERROR(status)) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "pci_ide_km_key_prog failed with status=0x%x\n", status));
    libspdm_zero_mem(&key_buffer, sizeof(key_buffer));
    return false;
  }

  TEEIO_DEBUG((TEEIO_DEBUG_INFO, "dev key_prog %s|%s|%s - sts=%02x\n", k_set_names[ks], direction_names[direction], substream_names[substream], kp_ack_status));
  dump_key_iv_in_key_prog(key_buffer.key, sizeof(key_buffer.key)/sizeof(uint32_t), key_buffer.iv, sizeof(key_buffer.iv)/sizeof(uint32_t));

  bool result = kp_ack_status == PCI_IDE_KM_KP_ACK_STATUS_SUCCESS;
  if(!result) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "pci_ide_km_key_prog failed with kp_ack_status=0x%x\n", kp_ack_status));
  } else {
    result = pcie_ide_partner_key_prog(group_context, ks, direction, substream, &key_buffer);
  }

  libspdm_zero_mem(&key_buffer, sizeof(key_buffer));
  return result;
}

static bool p2p_dut_key_set_go(pcie_ide_test_group_context_t *group_context, uint8_t ks, uint8_t direction)
{
  spdm_doe_context_t *spdm_doe = &group_context->spdm_doe;

  for(int substream = PCIE_IDE_SUB_STREAM_PR; substream < PCIE_IDE_SUB_STREAM_NUM; substream++) {
    TEEIO_DEBUG((TEEIO_DEBUG_INFO, "KSetGo %s|%s|%s\n", k_set_names[ks], direction_names[direction], substream_names[substream]));
    libspdm_return_t status = ide_km_key_set_go(spdm_doe->doe_context, spdm_doe->spdm_context, &spdm_doe->session_id,
                                                group_context->stream_id,
                                                m_k_sets[ks] | m_directions[direction] | m_substreams[substream],
                                                group_context->common.lower_port.port->port_index);
    if(LIBSPDM_STATUS_IS_ERROR(status)) {
      TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "KSetGo %s|%s|%s failed with 0x%x\n", k_set_names[ks], direction_names[direction], substream_names[substream], status));
      return false;
    }
  }

  return true;
}

/**
 * Program @ks in both endpoints of a peer2peer stream, then K_SET_GO:
 * RX of both endpoints first, then TX of both endpoints.
 * The stream registers are enabled if @enable_stream (first key set of the stream).
 */
static bool p2p_program_key_set(pcie_ide_test_group_context_t *group_context, uint8_t ks,
                                bool skip_ksetgo, bool enable_stream)
{
  ide_common_test_port_context_t *upper_port = &group_context->common.upper_port;
  ide_common_test_port_context_t *lower_port = &group_context->common.lower_port;
  TEST_IDE_TYPE ide_type = map_top_type_to_ide_type(group_context->common.top->type);

  TEEIO_ASSERT(ks < PCIE_IDE_STREAM_KS_NUM);

  for(int direction = PCIE_IDE_STREAM_RX; direction < PCIE_IDE_STREAM_DIRECTION_NUM; direction++) {
    for(int substream = PCIE_IDE_SUB_STREAM_PR; substream < PCIE_IDE_SUB_STREAM_NUM; substream++) {
      if(!p2p_key_prog(group_context, ks, direction, substream)) {
        return false;
      }
    }
  }

  if(skip_ksetgo) {
    return true;
  }

  if(!p2p_dut_key_set_go(group_context, ks, PCIE_IDE_STREAM_RX) ||
     !pcie_ide_partner_key_set_go(group_context, ks) ||
     !p2p_dut_key_set_go(group_context, ks, PCIE_IDE_STREAM_TX)) {
    return false;
  }

  if(enable_stream) {
    enable_ide_stream_in_ecap(lower_port->cfg_space_fd, lower_port->ecap_offset, ide_type, lower_port->ide_id, true);
    pcie_ide_partner_enable_stream(group_context, ide_type, true);
  }

  // wait for 10 ms for the devices to get ide ready
  libspdm_sleep(10 * 1000);

  // Now ide stream shall be in secure state in both endpoints
  return is_ide_stream_secure(ide_type,
                              upper_port->cfg_space_fd, upper_port->ecap_offset, upper_port->ide_id,
                              lower_port->cfg_space_fd, lower_port->ecap_offset, lower_port->ide_id);
}

// setup the ide stream between the DUT and its partner with key set @ks
bool pcie_ide_setup_stream(pcie_ide_test_group_context_t *group_context, uint8_t ks, bool skip_ksetgo)
{
  ide_common_test_port_context_t *upper_port = &group_context->common.upper_port;
  ide_common_test_port_context_t *lower_port = &group_context->common.lower_port;

  if(!pcie_ide_is_p2p(group_context)) {
    return setup_ide_stream(group_context->spdm_doe.doe_context, group_context->spdm_doe.spdm_context, &group_context->spdm_doe.session_id,
                            upper_port->mapped_kcbar_addr, group_context->stream_id, ks,
                            &group_context->k_set, group_context->rp_stream_index,
                            lower_port->port->port_index, group_context->common.top->type,
                            upper_port, lower_port, skip_ksetgo);
  }

  uint8_t dev_func_num;
  uint8_t bus_num;
  uint8_t segment;
  uint8_t max_port_index;
  uint32_t ide_reg_block[PCI_IDE_KM_IDE_REG_BLOCK_SUPPORTED_COUNT] = {0};
  uint32_t ide_reg_block_count = PCI_IDE_KM_IDE_REG_BLOCK_SUPPORTED_COUNT;

  libspdm_return_t status = pci_ide_km_query(group_context->spdm_doe.doe_context, group_context->spdm_doe.spdm_context,
                                             &group_context->spdm_doe.session_id, lower_port->port->port_index,
                                             &dev_func_num, &bus_num, &segment, &max_port_index,
                                             ide_reg_block, &ide_reg_block_count);
  if (LIBSPDM_STATUS_IS_ERROR(status)) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "pci_ide_km_query failed with status=0x%x\n", status));
    return false;
  }

  return p2p_program_key_set(group_context, ks, skip_ksetgo, true);
}

// switch the ide stream between the DUT and its partner to key set @ks
bool pcie_ide_key_switch(pcie_ide_test_group_context_t *group_context, uint8_t ks, bool skip_ksetgo)
{
  ide_common_test_port_context_t *upper_port = &group_context->common.upper_port;
  ide_common_test_port_context_t *lower_port = &group_context->common.lower_port;

  if(!pcie_ide_is_p2p(group_context)) {
    return ide_key_switch_to(group_context->spdm_doe.doe_context, group_context->spdm_doe.spdm_context, &group_context->spdm_doe.session_id,
                             upper_port->mapped_kcbar_addr, group_context->stream_id,
                             &group_context->k_set, group_context->rp_stream_index,
                             lower_port->port->port_index, group_context->common.top->type,
                             upper_port, lower_port, ks, skip_ksetgo);
  }

  TEST_IDE_TYPE ide_type = map_top_type_to_ide_type(group_context->common.top->type);
  if(!is_ide_enabled(upper_port->cfg_space_fd, ide_type, upper_port->ide_id, upper_port->ecap_offset)) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "upper_port ide is not enabled.\n"));
    return false;
  }
  if(!is_ide_enabled(lower_port->cfg_space_fd, ide_type, lower_port->ide_id, lower_port->ecap_offset)) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "lower_port ide is not enabled.\n"));
    return false;
  }

  // The endpoints keep the keys of both key sets, no key/iv slot is allocated as in the rootport KCBar.
  return p2p_program_key_set(group_context, ks, skip_ksetgo, false);
}
