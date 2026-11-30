// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "fw.h"
#include "iwxreg.h"
#include <cstring>

enum class QueueConfigApi { Legacy, V3, Unsupported };

// MA commands are synchronous. The slot index alone cannot identify
// which command was answered. Narrow commands may echo in the long group.
inline bool ma_command_reply_matches(uint32_t id, const iwx_cmd_header &hdr) {
  if (iwx_command_failed(hdr)) return true;
  const unsigned group = iwx_cmd_groupid(id);
  return iwx_cmd_opcode(id) == hdr.cmd &&
         (hdr.group_id == group || (group == IWX_LEGACY_GROUP && hdr.group_id == IWX_LONG_GROUP));
}

inline QueueConfigApi queue_config_api(const Firmware &fw) {
  const uint8_t ver = fw.cmd_version(IWX_DATA_PATH_GROUP, IWX_SCD_QUEUE_CONFIG_CMD);
  if (ver == IWX_FW_CMD_VER_UNKNOWN && !fw.has_capa(IWX_UCODE_TLV_CAPA_MLD_API_SUPPORT))
    return QueueConfigApi::Legacy;
  if (ver == 3 && fw.notif_version(IWX_DATA_PATH_GROUP, IWX_SCD_QUEUE_CONFIG_CMD) == 2)
    return QueueConfigApi::V3;
  return QueueConfigApi::Unsupported;
}

inline bool decode_queue_assignment(const std::vector<uint8_t> &bytes, QueueConfigApi api,
                                    unsigned &qid, unsigned &write_pointer) {
  if (bytes.size() != sizeof(iwx_rx_packet) + sizeof(iwx_tx_queue_cfg_rsp)) return false;
  const auto *pkt = reinterpret_cast<const iwx_rx_packet *>(bytes.data());
  const uint8_t group = pkt->hdr.group_id;
  const bool legacy = api == QueueConfigApi::Legacy && pkt->hdr.cmd == IWX_SCD_QUEUE_CFG &&
                      (group == IWX_LEGACY_GROUP || group == IWX_LONG_GROUP);
  const bool v3 = api == QueueConfigApi::V3 && pkt->hdr.cmd == IWX_SCD_QUEUE_CONFIG_CMD &&
                  group == IWX_DATA_PATH_GROUP;
  if ((!v3 && !legacy) || iwx_rx_packet_payload_len(pkt) != sizeof(iwx_tx_queue_cfg_rsp)) return false;
  iwx_tx_queue_cfg_rsp rsp;
  std::memcpy(&rsp, pkt->data, sizeof(rsp));
  const unsigned queue = le16toh(rsp.queue_number);
  // Our transmitted device command carries qid in an eight-bit header.
  if (rsp.flags || queue == IWX_DQA_CMD_QUEUE || queue > UINT8_MAX) return false;
  qid = queue;
  write_pointer = le16toh(rsp.write_pointer);
  return true;
}
