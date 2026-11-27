// SPDX-License-Identifier: GPL-2.0-only
/* Includes the register header (third_party/iwx/if_iwxreg.h) with the layout
 * the firmware expects under either compiler. With clang its __packed
 * attributes do the work. With MSVC every struct is packed by #pragma pack(1);
 * the six structs there without __packed have no padding to lose (all their
 * fields fall on natural boundaries), so the layout is the same, which
 * tests/selftest checks against the iwlwifi sizes. */
#pragma once

#include "compat.h"

#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4200 4201 4505 4214)
#pragma pack(push, 1)
#endif
#include "../third_party/iwx/if_iwxreg.h"
/* The AX210 family's receive transfer descriptor, which itlwm defines in
 * ItlIwx.cpp rather than the header (Linux: struct iwl_rx_transfer_desc). */
struct iwx_rx_transfer_desc {
  uint16_t rbid;
  uint16_t reserved[3];
  uint64_t addr;
} __packed;
/* iwlwifi fw/api/datapath.h, RLC_CONFIG_CMD_API_S_VER_2. The MA PHY v4
 * leaves rxchain_info reserved and configures the receive chains separately. */
constexpr uint8_t kRlcConfigCmd = 0x08; /* DATA_PATH_GROUP */
struct iwx_rlc_config_cmd_v2 {
  uint32_t phy_id;
  uint32_t rx_chain_info, rlc_reserved;
  uint32_t chain_a_sad_mode, chain_b_sad_mode, mac_id, sad_reserved;
  uint8_t flags, reserved[3];
} __packed;
#ifdef _MSC_VER
#pragma pack(pop)
#pragma warning(pop)
#endif
