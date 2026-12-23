// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "iwxreg.h"

/* The same-width shortcut was measured only on Ma. */
constexpr bool iwx_refresh_link_rates(bool ma, unsigned old_width, unsigned new_width) {
  return !ma || old_width != new_width;
}

/* An AWDL schedule is not evidence that a passive channel is in use.
 * Require a recent beacon or probe response on that exact secondary. */
constexpr bool iwx_ma_follow_allowed(unsigned flags, unsigned width, unsigned limit,
                                     uint64_t heard_us, uint64_t now_us) {
  if (!(flags & IWX_NVM_CHANNEL_VALID) || (flags & (IWX_NVM_CHANNEL_RADAR | IWX_NVM_CHANNEL_DFS)) ||
      !width || width > limit)
    return false;
  return (flags & IWX_NVM_CHANNEL_ACTIVE) ||
         (heard_us && now_us >= heard_us && now_us - heard_us < 6000000);
}

/* The primary channel's position relative to the 80 MHz center. Keep this
 * geometry separate from the firmware's regulatory check. */
constexpr int iwx_primary80_position(unsigned channel) {
  constexpr unsigned starts[] = {36, 52, 100, 116, 132, 149, 165};
  constexpr int positions[] = {IWX_PHY_VHT_CTRL_POS_2_BELOW, IWX_PHY_VHT_CTRL_POS_1_BELOW,
                               IWX_PHY_VHT_CTRL_POS_1_ABOVE, IWX_PHY_VHT_CTRL_POS_2_ABOVE};
  for (unsigned lo : starts)
    if (channel >= lo && channel <= lo + 12 && (channel - lo) % 4 == 0)
      return positions[(channel - lo) / 4];
  return -1;
}
