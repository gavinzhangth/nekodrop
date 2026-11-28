// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "iwxreg.h"
#include "radio_backend.h"
#include <algorithm>
#include <vector>

inline size_t hdrlen_80211(const uint8_t *f, size_t len) {
  if (len < 10) return 0;
  const uint8_t type = f[0] & 0x0c;
  size_t header = 24;
  if (type == 0x04) {
    const uint8_t subtype = f[0] & 0xf0;
    header = (subtype == 0xc0 || subtype == 0xd0) ? 10 : 16;
  } else if (type == 0x08) {
    if ((f[1] & 3) == 3) header += 6;
    if (f[0] & 0x80) header += (f[1] & 0x80) ? 6 : 2; // QoS control, optionally HT control
  } else if (type == 0 && (f[1] & 0x80)) {
    header += 4; // management frame with HT control
  }
  return header <= len ? header : 0;
}

// The frame borrows the DMA packet, or scratch when firmware inserted padding.
// radio_main handles a possible trailing FCS after this step.
inline bool decode_rx_mpdu(const uint8_t *payload, size_t len, bool gen3, bool rada,
                           std::vector<uint8_t> &scratch, RxFrame &out) {
  const size_t desc_size = gen3 ? sizeof(iwx_rx_mpdu_desc) : IWX_RX_DESC_SIZE_V1;
  if (len < desc_size) return false;
  const auto *desc = reinterpret_cast<const iwx_rx_mpdu_desc *>(payload);
  const uint16_t status = le16toh(desc->status);
  constexpr uint16_t good = IWX_RX_MPDU_RES_STATUS_CRC_OK | IWX_RX_MPDU_RES_STATUS_OVERRUN_OK;
  if ((status & good) != good) return false;
  size_t size = le16toh(desc->mpdu_len);
  if (size > len - desc_size) return false;
  const uint8_t *frame = payload + desc_size;
  const size_t header = hdrlen_80211(frame, size);
  if (!header) return false;
  if (desc->mac_flags2 & IWX_RX_MPDU_MFLG2_PAD) {
    if (size - header < 2) return false;
    scratch.assign(frame, frame + header);
    scratch.insert(scratch.end(), frame + header + 2, frame + size);
    frame = scratch.data();
    size -= 2;
  }
  const unsigned a = gen3 ? desc->v3.energy_a : desc->v1.energy_a;
  const unsigned b = gen3 ? desc->v3.energy_b : desc->v1.energy_b;
  const int dbm = -static_cast<int>(std::min({a ? a : 127u, b ? b : 127u, 127u}));
  const uint8_t channel = gen3 ? desc->v3.channel : desc->v1.channel;
  const uint32_t rate = le32toh(gen3 ? desc->v3.rate_n_flags : desc->v1.rate_n_flags);
  out = {frame, size, static_cast<int8_t>(dbm), channel, rate, status, rada};
  return true;
}
