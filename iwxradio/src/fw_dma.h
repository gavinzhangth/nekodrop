// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "dma.h"
#include "fw.h"
#include "iwxreg.h"
#include <cstring>

/* Both the image-loader pointer and runtime-section tables use device
 * addresses. Zero denotes an unused slot in the tables. */
template<class Allocate>
DmaBuf stage_fw_section(const FwSection &section, Allocate &allocate) {
  if (!section.data || !section.len) return {};
  DmaBuf b = allocate(section.len, DmaPool::kPageBytes);
  if (!b || b.size < section.len || !b.pa || b.pa % DmaPool::kPageBytes ||
      section.len - 1 > UINT64_MAX - b.pa) return {};
  std::memcpy(b.va, section.data, section.len);
  return b;
}

/* The caller owns the pool until the card stops. Publish the context to the
 * device only after all three tables and the image loader have been staged. */
template<class Allocate>
bool stage_fw_image(const FwRuntimeImage &image, iwx_context_info_dram &dram,
                    std::vector<DmaBuf> &held, Allocate allocate) {
  const auto copy = [&](const std::vector<FwSection> &sections, uint64_t (&table)[IWX_MAX_DRAM_ENTRY]) {
    if (sections.size() > IWX_MAX_DRAM_ENTRY) return false;
    for (size_t i = 0; i < sections.size(); ++i) {
      DmaBuf b = stage_fw_section(sections[i], allocate);
      if (!b) return false;
      table[i] = htole64(b.pa);
      held.push_back(b);
    }
    return true;
  };
  return copy(image.lmac, dram.lmac_img) && copy(image.umac, dram.umac_img) &&
         copy(image.paging, dram.virtual_img);
}
