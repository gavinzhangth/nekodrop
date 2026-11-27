// SPDX-License-Identifier: GPL-2.0-only
/* Real firmware tests run with build-radio.ps1 -TestMeteorLake.
 * The byte buffers below stand in for DMA memory; no device is opened. */
#pragma once
#include "../src/pnvm_dma.h"
#include "../src/plat.h"

inline int mtl_tests(const char *dir, const char *legacy_dir) {
  int failures = 0;
  auto check = [&](bool ok, const char *name) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", name);
    if (!ok) ++failures;
  };
  auto tlv = [](std::vector<uint8_t> &out, uint32_t type, const std::vector<uint8_t> &body) {
    size_t pos = out.size();
    const uint32_t length = static_cast<uint32_t>(body.size());
    out.resize(pos + 8 + ((body.size() + 3) & ~size_t(3)));
    std::memcpy(out.data() + pos, &type, 4);
    std::memcpy(out.data() + pos + 4, &length, 4);
    if (length) std::memcpy(out.data() + pos + 8, body.data(), length);
  };
  std::string error;
  static_assert(sizeof(iwx_rlc_config_cmd) == 32 && offsetof(iwx_rlc_config_cmd, rlc) == 4);
  static_assert(offsetof(iwx_phy_context_cmd, lmac_id) == 16 && offsetof(iwx_phy_context_cmd, rxchain_info) == 20);
  // Prefix fields and lengths from the firmware ABI, with an IMR tail for v6.
  iwx_alive_resp_v5 record{};
  record.status = IWX_ALIVE_STATUS_OK;
  record.sku_id.data[2] = 0x12345678;
  record.umac_data.dbg_ptrs.error_info_addr = 0x1234;
  std::array<uint8_t, sizeof(record) + 16> alive_bytes{};
  std::memcpy(alive_bytes.data(), &record, sizeof(record));
  FwAlive alive;
  check(decode_alive(6, alive_bytes.data(), alive_bytes.size(), alive) && alive.status == IWX_ALIVE_STATUS_OK &&
        alive.sku[2] == 0x12345678 && alive.umac_error == 0x1234, "ALIVE v6 reads SKU before IMR");
  check(!decode_alive(6, alive_bytes.data(), sizeof(record), alive) &&
        !decode_alive(8, alive_bytes.data(), alive_bytes.size(), alive), "ALIVE refuses short and unknown layouts");
  check(decode_alive(5, alive_bytes.data(), sizeof(record), alive) &&
        decode_alive(IWX_FW_CMD_VER_UNKNOWN, alive_bytes.data(), sizeof(iwx_alive_resp_v4), alive) &&
        alive.sku[2] == 0, "legacy ALIVE v4/v5 layouts");
  Firmware fw;
  std::vector<uint8_t> image(sizeof(iwx_tlv_ucode_header));
  const uint32_t magic = IWX_TLV_UCODE_MAGIC;
  std::memcpy(image.data() + 4, &magic, 4);
  tlv(image, IWX_UCODE_TLV_SEC_RT, {0, 0, 0, 0, 42});
  tlv(image, IWX_UCODE_TLV_ENABLED_CAPABILITIES, {0, 0, 0, 8, 1, 0, 0, 0});
  check(fw.parse(image, error) && !fw.has_capa(0), "TLV out-of-range capability index");
  auto broken = image;
  tlv(broken, IWX_UCODE_TLV_CMD_VERSIONS, {1, 2, 3});
  check(!fw.parse(broken, error), "TLV partial command entry rejected");
  broken = image;
  broken.push_back(0);
  check(!fw.parse(broken, error), "TLV partial header rejected");
  broken = image;
  tlv(broken, 0x1234, {1});
  broken.pop_back();
  check(!fw.parse(broken, error), "TLV truncated alignment rejected");
  check(fw.regular.size() == 1 && fw.regular[0].data[0] == 42, "failed reload preserves previous firmware");
  check(fw.parse(image, error) && fw.regular.size() == 1, "firmware reload replaces all section views");

  std::vector<uint8_t> bytes;
  tlv(bytes, IWX_UCODE_TLV_PNVM_SKU, {1,0,0,0, 2,0,0,0, 3,0,0,0});
  tlv(bytes, IWX_UCODE_TLV_HW_TYPE, {0x44,0,0x0d,1});
  tlv(bytes, IWX_UCODE_TLV_SEC_RT, {0xee,0xee,0xdd,0xdd});
  tlv(bytes, IWX_UCODE_TLV_SEC_RT, {0,0,0,0, 11,12});
  tlv(bytes, 7, {0,0,0,0, 1,0,0,0, 13}); /* MEM_DESC */
  std::vector<PnvmSection> sections;
  bool ok = parse_pnvm(bytes, 0x44, 0x10d, sections, error) && sections.size() == 1 &&
            sections[0].sku == std::array<uint32_t, 3>{1,2,3} && sections[0].chunks.size() == 2;
  check(ok, "PNVM SKU, MAC/RF, separator and memory descriptor");
  if (ok) {
    uint8_t first[8]{}, second[8]{};
    std::array<uint64_t, kPnvmMaxChunks> map{};
    std::vector<DmaBuf> buffers{{first, 0x100001000ull, sizeof(first)}, {second, 0x100002000ull, sizeof(second)}};
    DmaBuf table{reinterpret_cast<uint8_t *>(map.data()), 0x3000, sizeof(map)};
    check(pnvm_reservations(sections, true) == std::vector<size_t>{2,1} &&
          stage_pnvm(sections[0], bytes, true, buffers, table) &&
          map[0] == buffers[0].pa && map[1] == buffers[1].pa && !map[2] &&
          first[0] == 11 && first[1] == 12 && second[0] == 13, "fragmented PNVM address table and payloads");
    check(pnvm_reservations(sections, false) == std::vector<size_t>{3} &&
          stage_pnvm(sections[0], bytes, false, buffers, {}) && first[2] == 13, "legacy contiguous PNVM");
    buffers[1].size = 0;
    check(!stage_pnvm(sections[0], bytes, true, buffers, table), "PNVM undersized reservation rejected");
  }
  check(parse_pnvm(bytes, 0x37, 0x10d, sections, error) && sections.empty(), "PNVM excludes other MAC");
  bytes.pop_back();
  check(!parse_pnvm(bytes, 0x44, 0x10d, sections, error), "PNVM partial padding rejected");

  // Exercise the shipping PNVM files on every normal Intel build.
  if (legacy_dir) {
    for (const auto &p : std::vector<std::pair<const char *, uint32_t>>{
           {"iwlwifi-so-a0-gf-a0.pnvm", 0x37}, {"iwlwifi-so-a0-gf4-a0.pnvm", 0x37},
           {"iwlwifi-ty-a0-gf-a0.pnvm", 0x42}}) {
      check(plat_read_file(std::string(legacy_dir) + "/" + p.first, bytes, error) &&
            parse_pnvm(bytes, p.second, 0x10d, sections, error) && !sections.empty(), p.first);
    }
  }
  if (!dir) return failures;
  // Bz and Gl store their PNVM inside the ucode. Use the same parser as open().
  for (const auto &card : {cards::select(0x7740, 0x460, 0x0010a000),
                           cards::select(0x272b, 0x470, 0x00112000)}) {
    if (!fw.load(std::string(legacy_dir) + "/" + card.firmware, error) || !fw.pnvm_len) {
      check(false, card.firmware.c_str());
      continue;
    }
    bytes.assign(fw.pnvm, fw.pnvm + fw.pnvm_len);
    const bool hr = card.integrated;
    check(fw.notif_version(IWX_LEGACY_GROUP, IWX_ALIVE) == 7 &&
          parse_pnvm(bytes, hr ? 0x46 : 0x47, hr ? 0x10a : 0x112, sections, error) &&
          !sections.empty() && sections.front().chunks.size() == 2 &&
          sections.front().size == (hr ? 1692u : 29956u), card.firmware.c_str());
  }
  for (const auto api : {83, 89}) {
    const std::string path = std::string(dir) + "/iwlwifi-ma-b0-gf-a0-" + std::to_string(api) + ".ucode";
    if (!fw.load(path, error)) { check(false, error.c_str()); continue; }
    std::printf("     %s: %zu section records, IML %zu bytes\n", fw.version.c_str(), fw.regular.size(), fw.iml_len);
    check(fw.version.rfind(std::to_string(api) + ".", 0) == 0 && fw.regular.size() == 60 && fw.iml_len &&
          fw.has_capa(kMldApi) && fw.has_capa(kFragmentedPnvm) && fw.has_capa(129) == (api == 89) &&
          fw.notif_version(IWX_LEGACY_GROUP, IWX_ALIVE) == 6 &&
          fw.cmd_version(IWX_LONG_GROUP, IWX_PHY_CONTEXT_CMD) == 4 &&
          fw.cmd_version(IWX_DATA_PATH_GROUP, IWX_RLC_CONFIG_CMD) == 2 &&
          fw.cmd_version(IWX_MAC_CONF_GROUP, 8) == 2 &&
          fw.cmd_version(IWX_LONG_GROUP, IWX_MAC_CONTEXT_CMD) == IWX_FW_CMD_VER_UNKNOWN, path.c_str());
  }
  const std::string path = std::string(dir) + "/iwlwifi-ma-b0-gf-a0.pnvm";
  ok = plat_read_file(path, bytes, error) && parse_pnvm(bytes, 0x44, 0x10d, sections, error) &&
       sections.size() == 4 && pnvm_reservations(sections, true) == std::vector<size_t>{1656,12184};
  check(ok, "MA PNVM four hardware-matched SKUs and fragment lengths");
  if (ok) {
    const std::array<uint32_t,3> keys[] = {{0x610d1,0,0},{0x610d1,3,0},{0xa10d1,0,0},{0x510d1,0,0}};
    const size_t expected[] = {13660,13840,13584,13684};
    for (size_t i = 0; i < sections.size(); ++i)
      check(sections[i].sku == keys[i] && sections[i].size == expected[i], "MA PNVM SKU and total byte length");
  }
  return failures;
}
