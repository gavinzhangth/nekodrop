// SPDX-License-Identifier: GPL-2.0-only
/* Gen3 PNVM layout. Reserve before ALIVE, fill only the reported SKU.
 * See iwlwifi pcie/ctxt-info-v2.c, iwl_pcie_{load,set}_pnvm_segments. */
#pragma once
#include "dma.h"
#include "fw.h"
#include "iwxreg.h"
#include <algorithm>
#include <cstring>

inline std::vector<size_t> pnvm_reservations(const std::vector<PnvmSection> &sections, bool fragmented) {
  std::vector<size_t> sizes;
  for (const auto &s : sections) {
    const size_t count = fragmented ? s.chunks.size() : 1;
    if (sizes.size() < count) sizes.resize(count);
    for (size_t i = 0; i < count; ++i)
      sizes[i] = std::max(sizes[i], fragmented ? s.chunks[i].size : s.size);
  }
  return sizes;
}

inline bool stage_pnvm(const PnvmSection &s, const std::vector<uint8_t> &raw, bool fragmented,
                       const std::vector<DmaBuf> &buffers, DmaBuf map) {
  if (s.size == 0 || s.size > UINT32_MAX || s.chunks.empty() || s.chunks.size() > IWX_IPC_DRAM_MAP_ENTRY_NUM_MAX)
    return false;
  if (buffers.size() < (fragmented ? s.chunks.size() : 1)) return false;
  if (fragmented && (!map || map.size < sizeof(iwx_prph_scratch_mem_desc_addr_array))) return false;
  // Validate the entire SKU before changing any DMA-visible bytes. A bad
  // late chunk must leave the previously staged SKU and its table intact.
  size_t total = 0;
  for (size_t i = 0; i < s.chunks.size(); ++i) {
    const auto &chunk = s.chunks[i];
    const auto &buf = buffers[fragmented ? i : 0];
    const size_t dest = fragmented ? 0 : total;
    if (!buf || !chunk.size || dest > buf.size || chunk.size > buf.size - dest ||
        chunk.offset > raw.size() || chunk.size > raw.size() - chunk.offset ||
        chunk.size > s.size - total) return false;
    total += chunk.size;
  }
  if (total != s.size) return false;
  auto *addresses = reinterpret_cast<iwx_prph_scratch_mem_desc_addr_array *>(map.va);
  if (fragmented) std::memset(addresses, 0, sizeof(*addresses));
  size_t offset = 0;
  for (size_t i = 0; i < s.chunks.size(); ++i) {
    const auto &chunk = s.chunks[i];
    const auto &buf = buffers[fragmented ? i : 0];
    std::memcpy(buf.va + (fragmented ? 0 : offset), raw.data() + chunk.offset, chunk.size);
    if (fragmented) addresses->mem_descs[i] = htole64(buf.pa);
    offset += chunk.size;
  }
  return true;
}
