// SPDX-License-Identifier: GPL-2.0-only
/* The iwlwifi firmware file (TLV format) as the 22000 family loads it: one
 * "regular" image whose sections the card fetches itself through the context
 * info, plus the capability, API and command-version tables the driver
 * consults. Parsing follows itlwm's iwx_read_firmware. */
#pragma once

#include <cstdint>
#include <array>
#include <string>
#include <vector>

struct FwSection {
  uint32_t devoff = 0;
  const uint8_t *data = nullptr;
  size_t len = 0;
};

struct FwCmdVersion {
  uint8_t cmd, group, cmd_ver, notif_ver;
};

struct Firmware {
  Firmware() = default;
  Firmware(const Firmware &) = delete; /* section and IML pointers refer to raw */
  Firmware &operator=(const Firmware &) = delete;
  Firmware(Firmware &&) = default;
  Firmware &operator=(Firmware &&) = default;
  std::vector<uint8_t> raw;
  std::string version;
  std::vector<FwSection> regular; /* LMAC, separator, UMAC, separator, paging */
  uint32_t phy_config = 0;
  uint32_t calib_event_trigger = 0, calib_flow_trigger = 0;
  uint8_t ucode_api[16] = {};  /* bit per IWX_UCODE_TLV_API_* */
  uint8_t capa[24] = {};       /* bit per IWX_UCODE_TLV_CAPA_* (API 100 uses bit 128) */
  std::vector<FwCmdVersion> cmd_versions;
  /* AX210/Bz families: the image loader the card runs before the firmware, and
   * optional embedded PNVM data (TLV 74, present in BE200 API 100). */
  const uint8_t *iml = nullptr;
  size_t iml_len = 0;
  const uint8_t *pnvm = nullptr;
  size_t pnvm_len = 0;

  bool load(const std::string &path, std::string &error);
  bool parse(std::vector<uint8_t> bytes, std::string &error);
  bool has_api(unsigned bit) const;
  bool has_capa(unsigned bit) const;
  /* IWX_FW_CMD_VER_UNKNOWN (99) when the firmware does not say. */
  uint8_t cmd_version(uint8_t group, uint8_t cmd) const;
  uint8_t notif_version(uint8_t group, uint8_t cmd) const;
  bool has_ma_listener_api() const;
private:
  bool parse_image(std::string &error);
};

/* File offsets keep the PNVM view valid when its byte vector is moved. */
struct PnvmChunk { size_t offset, size; };
struct PnvmSection {
  std::array<uint32_t, 3> sku{};
  std::vector<PnvmChunk> chunks;
  size_t size = 0;
};
constexpr size_t kPnvmMaxChunks = 64; /* IPC_DRAM_MAP_ENTRY_NUM_MAX */
constexpr unsigned kFragmentedPnvm = 32, kMldApi = 110;
bool parse_pnvm(const std::vector<uint8_t> &raw, uint32_t mac, uint32_t rf,
                std::vector<PnvmSection> &sections, std::string &error);

struct FwAlive {
  uint16_t status = 0;
  std::array<uint32_t, 3> sku{};
  uint32_t lmac_error = 0, lmac2_error = 0, umac_error = 0;
};
bool decode_alive(uint8_t notif_ver, const uint8_t *payload, size_t len, FwAlive &alive);
