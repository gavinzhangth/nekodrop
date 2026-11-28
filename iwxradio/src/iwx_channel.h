// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "iwxreg.h"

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

// A firmware link must release the PHY before retuning. Record each accepted
// activation change so a retry after a rejected command starts at the right step.
template<class ModifyLink, class ModifyPhy>
int iwx_change_mld_channel(bool &active, ModifyLink link, ModifyPhy phy) {
  if (active) {
    const int err = link(false, IWX_LINK_CONTEXT_MODIFY_ACTIVE);
    if (err) return err;
    active = false;
  }
  int err = phy();
  if (err) return err;
  err = link(false, IWX_LINK_CONTEXT_MODIFY_RATES_INFO);
  if (err) return err;
  err = link(true, IWX_LINK_CONTEXT_MODIFY_ACTIVE | IWX_LINK_CONTEXT_MODIFY_RATES_INFO);
  if (!err) active = true;
  return err;
}
