// SPDX-License-Identifier: GPL-2.0-only
/* Real firmware tests run with build-radio.ps1 -TestMeteorLake.
 * The byte buffers below stand in for DMA memory; no device is opened. */
#pragma once
#include <windows.h>
#include <strsafe.h>
#include "../src/ma_probe_record.h"
#include "../src/fw_dma.h"
#include "../src/pnvm_dma.h"
#include "../src/tx_queue.h"
#include "../src/iwx_channel.h"
#include "../src/iwx_mpdu.h"
#include "../src/awdl_policy.h"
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
  static_assert(ma::csr_hw_rev == IWX_CSR_HW_REV && ma::csr_hw_rf_id == IWX_CSR_HW_RF_ID);
  wchar_t probe_record[384];
  constexpr auto capture_time = 134400000000000001LL;
  check(SUCCEEDED(ma::format_record(StringCchPrintfW, probe_record, capture_time, 0x7e40, 0x4090, 0x8086,
                                    0x20, 0x441, 0x10d000)) &&
        std::wstring(probe_record) == L"v=1 time=134400000000000001 pci=8086:7e40 subsys=40908086 pciRev=20 "
                                L"CSR_HW_REV=0x00000441 CSR_HW_RF_ID=0x0010d000 mac=44 macStep=1 rf=10d "
                                L"rfStep=0 dash=0 flavor=0 cdb=0 jacket=0 source=csr status=offline-candidate "
                                L"prefix=iwlwifi-ma-b0-gf-a0 offlineApi=89", "Windows D0 candidate capture format");
  check(SUCCEEDED(ma::format_record(StringCchPrintfW, probe_record, capture_time, 0x7e40, 0x4090, 0x8086,
                                    0x20, 0x440, 0)) &&
        std::wstring(probe_record).find(L"source=csr status=needs-crf prefix= offlineApi=0") != std::wstring::npos,
        "Windows D0 missing RFID has no firmware grant");
  check(SUCCEEDED(ma::format_record(StringCchPrintfW, probe_record, capture_time, 0x7e40, 0x4090, 0x8086,
                                    0x20, 0x441, 0x300007a3)) &&
        std::wstring(probe_record).find(L"rf=0 rfStep=7 dash=a flavor=3 cdb=1 jacket=1 "
                                        L"source=csr status=needs-crf prefix= offlineApi=0") != std::wstring::npos,
        "Missing RF type preserves the other readable RF fields");
  const auto unexpected = ma::identify(0x7e40, 0x431, 0x2010d7a3);
  check(std::strcmp(unexpected.status, "unexpected-mac") == 0 && unexpected.rf == 0x10d &&
        unexpected.rf_step == 7 && unexpected.jacket && !unexpected.prefix[0] && !unexpected.offline_api,
        "Unexpected MAC records the RF without selecting firmware");
  for (const unsigned device : {0x7e40, 0x2729}) {
    struct Case { unsigned rev, rf; const char *prefix; };
    const Case cases[] = {
      {0x440,0x10d7a3,"iwlwifi-ma-a0-gf-a0"}, {0x441,0x1010d100,"iwlwifi-ma-b0-gf4-a0"},
      {0x442,0x105000,"iwlwifi-ma-c0-jf-b0"}, {0x442,0x108100,"iwlwifi-ma-c0-jf-b0"},
      {0x441,0x10a000,"iwlwifi-ma-b0-hr-b0"}, {0x441,0x10c000,"iwlwifi-ma-b0-hr-b0"},
      {0x44e,0x112f00,"iwlwifi-ma-a0-fm-z0"}, {0x44f,0x113e00,"iwlwifi-ma-z0-wh-a0"},
      {0x444,0x114200,"iwlwifi-ma-e0-pe-c0"}
    };
    for (const auto &c : cases) {
      const auto v = ma::identify(device, c.rev, c.rf);
      check(std::strcmp(v.prefix, c.prefix) == 0 && !v.offline_api, c.prefix);
    }
    const auto gf = ma::identify(device, 0x441, 0x2010d7a3);
    check(gf.offline_api == 89 && gf.rf_step == 7 && gf.dash == 10 && gf.flavor == 3 && gf.jacket,
          "MA raw fields and offline firmware grant");
    const ma::CrfSnapshot otp{0x02080410, 0}, wfpm{0x02000410, 16}, invalid{0x532, 0};
    check(ma::identify(device, 0x441, 0, &otp).effective_rf == 0x1010d200 &&
          ma::identify(device, 0x441, 0, &wfpm).from_crf &&
          !ma::identify(device, 0x441, 0x0010d000, &wfpm).from_crf &&
          !*ma::identify(device, 0x441, 0, &invalid).prefix &&
          !*ma::identify(device, 0x441, ~0u, &otp).prefix &&
          !*ma::identify(device, 0x441, 0).prefix,
          "blank OTP needs trusted CRF/WFPM, direct CSR wins");
    for (const auto &[crf, rf] : std::vector<std::pair<unsigned,unsigned>>{
          {0x201,0x108},{0x202,0x105},{0x501,0x10c},{0x504,0x10a},{0x503,0x10a},
          {0x410,0x10d},{0x910,0x112},{0xa10,0x113},{0xa30,0x114}}) {
      const ma::CrfSnapshot snapshot{0x03000000u | crf, 16};
      const auto v = ma::identify(device, 0x440, 0, &snapshot);
      check(v.from_crf && v.rf == rf && v.rf_step == 3 && v.cdb, "CRF type/step and WFPM CDB mapping");
    }
  }
  // Wire offsets from iwlwifi fw/api/rx.h. Construct the notification without
  // using the C++ descriptor so a layout mistake cannot cancel in the test.
  static_assert(IWX_RX_DESC_SIZE_V1 == 48 && sizeof(iwx_rx_mpdu_desc) == 64);
  for (bool gen3 : {false, true}) {
    const size_t prefix = gen3 ? 64 : 48;
    std::vector<uint8_t> packet(prefix + 30), scratch;
    RxFrame rx{};
    packet[0] = 30;
    packet[12] = IWX_RX_MPDU_RES_STATUS_CRC_OK | IWX_RX_MPDU_RES_STATUS_OVERRUN_OK;
    packet[gen3 ? 36 : 28] = 0x42;
    packet[gen3 ? 40 : 32] = 65;
    packet[gen3 ? 41 : 33] = 47;
    packet[gen3 ? 42 : 34] = 44;
    packet[prefix] = 0xd0; // action management frame
    packet[prefix + 24] = 127;
    auto decode = [&] { return decode_rx_mpdu(packet.data(), packet.size(), gen3, false, scratch, rx); };
    check(decode() && rx.data == packet.data() + prefix && rx.len == 30 && rx.data[24] == 127 &&
          rx.dbm == -47 && rx.channel == 44 && rx.rate_n_flags == 0x42, "RX action frame and channel metadata");
    packet[prefix] = 0x88; // QoS data has a 26-byte header
    packet[3] = IWX_RX_MPDU_MFLG2_PAD;
    packet[prefix + 26] = packet[prefix + 27] = 0xee;
    packet[prefix + 28] = 0xaa;
    packet[prefix + 29] = 0xbb;
    check(decode() && rx.data == scratch.data() && rx.len == 28 &&
          rx.data[26] == 0xaa && rx.data[27] == 0xbb, "RX strips only firmware padding");
    packet[0] = 27;
    check(!decode(), "RX rejects truncated padding");
    packet[0] = 31;
    check(!decode(), "RX rejects length past DMA buffer");
    packet[0] = 30;
    packet[12] = IWX_RX_MPDU_RES_STATUS_CRC_OK;
    check(!decode(), "RX drops FIFO overrun");
    packet[12] = IWX_RX_MPDU_RES_STATUS_OVERRUN_OK;
    check(!decode(), "RX drops bad CRC");
    packet.resize(prefix - 1);
    check(!decode(), "RX rejects truncated descriptor");
  }
  uint8_t short_control[10]{0xb4}; // RTS requires 16 bytes, ACK requires 10
  check(!hdrlen_80211(short_control, sizeof(short_control)), "RX rejects short RTS header");
  {
    constexpr size_t desc = sizeof(iwx_rx_mpdu_desc);
    constexpr size_t frame_size = 45; // 24-byte action header, 16 fixed bytes, one version TLV
    std::vector<uint8_t> packet(desc + frame_size + 4), scratch;
    auto *frame = packet.data() + desc;
    packet[0] = frame_size + 4;
    packet[12] = IWX_RX_MPDU_RES_STATUS_CRC_OK | IWX_RX_MPDU_RES_STATUS_OVERRUN_OK;
    frame[0] = 0xd0; frame[24] = 0x7f; frame[26] = 0x17; frame[27] = 0xf2; frame[28] = 8;
    frame[40] = 21; frame[41] = 2; frame[43] = 0x31;
    const uint32_t fcs = awdl::crc32_ieee(frame, frame_size);
    std::memcpy(frame + frame_size, &fcs, sizeof(fcs));
    RxFrame rx{};
    const bool received = decode_rx_mpdu(packet.data(), packet.size(), true, false, scratch, rx);
    const size_t length = received ? awdl::strip_valid_fcs(rx.data, rx.len) : 0;
    const auto fit = awdl::awdl_tlv_fit(rx.data, length);
    check(length == frame_size && awdl::is_awdl_action(rx.data, length) && fit.has_version && !fit.left,
          "MA RX descriptor delivers exact AWDL action TLVs after FCS removal");
  }
  short_control[0] = 0xd4;
  check(hdrlen_80211(short_control, sizeof(short_control)) == 10, "RX accepts ACK header");
  // A firmware rejection at each stage must stop subsequent commands.
  // Retry a rejected command with the link state actually acknowledged so far.
  for (unsigned fail_at = 0; fail_at <= 4; ++fail_at) {
    bool active = true;
    std::vector<int> calls;
    auto step = [&](int command) {
      calls.push_back(command);
      return calls.size() == fail_at ? EIO : 0;
    };
    auto link = [&](bool enable, uint32_t mask) {
      if (enable && mask == (IWX_LINK_CONTEXT_MODIFY_ACTIVE | IWX_LINK_CONTEXT_MODIFY_RATES_INFO))
        return step(4);
      if (!enable && mask == IWX_LINK_CONTEXT_MODIFY_RATES_INFO) return step(3);
      if (!enable && mask == IWX_LINK_CONTEXT_MODIFY_ACTIVE) return step(1);
      return step(-1);
    };
    auto phy = [&] { return step(2); };
    const std::vector<int> sequence{1,2,3,4};
    const int err = iwx_change_mld_channel(active, link, phy);
    check(calls == std::vector<int>(sequence.begin(), fail_at ? sequence.begin() + fail_at : sequence.end()) &&
          err == (fail_at ? EIO : 0) && active == (fail_at <= 1),
          "MLD retune records acknowledged link state");
    if (fail_at) {
      const size_t before = calls.size();
      check(iwx_change_mld_channel(active, link, phy) == 0 && active &&
            std::vector<int>(calls.begin() + before, calls.end()) ==
                std::vector<int>(sequence.begin() + (fail_at > 1), sequence.end()),
            "MLD retune retry respects inactive link");
    }
  }
  // Capture the complete RX header and v2 assignment in its on-wire order.
  std::vector<uint8_t> reply{12,0,0,0, IWX_SCD_QUEUE_CONFIG_CMD,IWX_DATA_PATH_GROUP,1,0,
                             7,0, 0,0, 0x34,0x12, 0,0};
  unsigned qid = 0, wp = 0;
  check(decode_queue_assignment(reply, QueueConfigApi::V3, qid, wp) && qid == 7 && wp == 0x1234,
        "SCD v3 accepts v2 response and full write pointer");
  for (auto [offset, value] : std::vector<std::pair<size_t,uint8_t>>{
           {0,11}, {4,IWX_REPLY_ERROR}, {5,IWX_CMD_FAILED_MSK}, {8,0}, {9,1}, {10,1}}) {
    auto bad = reply;
    bad[offset] = value;
    check(!decode_queue_assignment(bad, QueueConfigApi::V3, qid, wp) && qid == 7 && wp == 0x1234,
          "SCD refuses malformed or failed allocation");
  }
  reply[4] = IWX_SCD_QUEUE_CFG;
  reply[5] = IWX_LONG_GROUP;
  check(decode_queue_assignment(reply, QueueConfigApi::Legacy, qid, wp) &&
        !decode_queue_assignment(reply, QueueConfigApi::V3, qid, wp), "legacy SCD reply group");
  reply.pop_back();
  check(!decode_queue_assignment(reply, QueueConfigApi::Legacy, qid, wp), "SCD refuses short DMA response");
  check(iwx_command_failed({IWX_REPLY_ERROR, IWX_LEGACY_GROUP, 0, 0}) &&
        iwx_command_failed({IWX_REPLY_ERROR, IWX_LONG_GROUP, 0, 0}) &&
        iwx_command_failed({IWX_PHY_CONTEXT_CMD, IWX_CMD_FAILED_MSK, 0, 0}) &&
        !iwx_command_failed({IWX_REPLY_ERROR, IWX_DATA_PATH_GROUP, 0, 0}),
        "host command errors are scoped to the reply group");
  Firmware unrecognized;
  const auto scd = IWX_WIDE_ID(IWX_DATA_PATH_GROUP, IWX_SCD_QUEUE_CONFIG_CMD);
  check(ma_command_reply_matches(scd, {IWX_SCD_QUEUE_CONFIG_CMD,IWX_DATA_PATH_GROUP,1,0}) &&
        !ma_command_reply_matches(scd, {IWX_SCD_QUEUE_CONFIG_CMD,IWX_LONG_GROUP,1,0}) &&
        !ma_command_reply_matches(scd, {IWX_PHY_CONTEXT_CMD,IWX_DATA_PATH_GROUP,1,0}) &&
        ma_command_reply_matches(IWX_PHY_CONTEXT_CMD, {IWX_PHY_CONTEXT_CMD,IWX_LONG_GROUP,1,0}) &&
        ma_command_reply_matches(scd, {IWX_REPLY_ERROR,IWX_LEGACY_GROUP,1,0}),
        "MA command slot refuses mismatched replies and accepts explicit rejection");
  unrecognized.cmd_versions.push_back({IWX_SCD_QUEUE_CONFIG_CMD,IWX_DATA_PATH_GROUP,4,2});
  check(queue_config_api(unrecognized) == QueueConfigApi::Unsupported, "unknown queue command refused");
  unrecognized.cmd_versions.front().cmd_ver = 3;
  unrecognized.cmd_versions.front().notif_ver = 1;
  check(queue_config_api(unrecognized) == QueueConfigApi::Unsupported, "unknown queue response refused");
  static_assert(sizeof(iwx_rlc_config_cmd) == 32 && offsetof(iwx_rlc_config_cmd, rlc) == 4);
  static_assert(offsetof(iwx_sta_cfg_cmd_v2, use_ldpc_x2_cw) == sizeof(iwx_sta_cfg_cmd_v1));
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
  check(fw.regular.lmac.size() == 1 && fw.regular.lmac[0].data[0] == 42, "failed reload preserves previous firmware");
  check(fw.parse(image, error) && fw.regular.lmac.size() == 1 && fw.regular.umac.empty() &&
        fw.regular.paging.empty(), "firmware reload replaces all section views");
  const std::vector<uint8_t> cpu_sep{0xcc,0xcc,0xff,0xff}, paging_sep{0xbb,0xbb,0xaa,0xaa};
  broken = image;
  tlv(broken, IWX_UCODE_TLV_SEC_RT, paging_sep);
  check(!fw.parse(broken, error), "paging separator before CPU separator rejected");
  broken = image;
  tlv(broken, IWX_UCODE_TLV_SEC_RT, cpu_sep);
  tlv(broken, IWX_UCODE_TLV_SEC_RT, {0,0,0,0, 43});
  tlv(broken, IWX_UCODE_TLV_SEC_RT, paging_sep);
  tlv(broken, IWX_UCODE_TLV_SEC_RT, {0,0,0,0, 44});
  tlv(broken, IWX_UCODE_TLV_SEC_RT, paging_sep);
  tlv(broken, IWX_UCODE_TLV_SEC_RT, {0,0,0,0, 45});
  check(!fw.parse(broken, error), "extra separator cannot hide trailing firmware sections");
  broken = image;
  tlv(broken, IWX_UCODE_TLV_SEC_RT, {0,0,0,0});
  check(!fw.parse(broken, error), "zero-length runtime payload rejected before DMA");
  broken = image;
  for (unsigned i = 1; i < IWX_MAX_DRAM_ENTRY; ++i) tlv(broken, IWX_UCODE_TLV_SEC_RT, {0,0,0,0, 42});
  check(fw.parse(broken, error) && fw.regular.lmac.size() == 64, "full LMAC address table accepted");
  tlv(broken, IWX_UCODE_TLV_SEC_RT, {0,0,0,0, 43});
  check(!fw.parse(broken, error) && fw.regular.lmac.size() == 64, "oversize LMAC table rejected before replacing image");
  {
    std::vector<uint8_t> payload(4097, 42), dest(4097, 0);
    FwRuntimeImage one;
    one.lmac.push_back({payload.data(), payload.size()});
    for (uint64_t addr : {uint64_t(0), uint64_t(0x100000001ull), UINT64_MAX - 4095}) {
      iwx_context_info_dram dram{};
      std::vector<DmaBuf> held;
      const auto invalid = [&](size_t, size_t) { return DmaBuf{dest.data(), addr, dest.size()}; };
      check(!stage_fw_image(one, dram, held, invalid) && held.empty() && !dram.lmac_img[0] && !dest[0],
            "zero, unaligned or wrapping DMA address rejected before copying");
    }
  }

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
    iwx_prph_scratch_mem_desc_addr_array map{};
    std::vector<DmaBuf> buffers{{first, 0x100001000ull, sizeof(first)}, {second, 0x100002000ull, sizeof(second)}};
    DmaBuf table{reinterpret_cast<uint8_t *>(&map), 0x3000, sizeof(map)};
    check(pnvm_reservations(sections, true) == std::vector<size_t>{2,1} &&
          stage_pnvm(sections[0], bytes, true, buffers, table) &&
          map.mem_descs[0] == buffers[0].pa && map.mem_descs[1] == buffers[1].pa && !map.mem_descs[2] &&
          first[0] == 11 && first[1] == 12 && second[0] == 13, "fragmented PNVM address table and payloads");
    check(pnvm_reservations(sections, false) == std::vector<size_t>{3} &&
          stage_pnvm(sections[0], bytes, false, buffers, {}) && first[2] == 13, "legacy contiguous PNVM");
    buffers[1].size = 0;
    first[0] = 55;
    map.mem_descs[0] = 66;
    check(!stage_pnvm(sections[0], bytes, true, buffers, table) && first[0] == 55 && map.mem_descs[0] == 66,
          "failed PNVM staging preserves prior DMA data and address table");
  }
  check(parse_pnvm(bytes, 0x37, 0x10d, sections, error) && sections.empty(), "PNVM excludes other MAC");
  bytes.pop_back();
  check(!parse_pnvm(bytes, 0x44, 0x10d, sections, error), "PNVM partial padding rejected");

  {
    std::vector<uint8_t> full;
    tlv(full, IWX_UCODE_TLV_PNVM_SKU, {1,0,0,0, 0,0,0,0, 0,0,0,0});
    tlv(full, IWX_UCODE_TLV_HW_TYPE, {0x44,0,0x0d,1});
    uint8_t payloads[64]{};
    std::vector<DmaBuf> buffers;
    for (unsigned i = 0; i < 64; ++i) {
      tlv(full, IWX_UCODE_TLV_SEC_RT, {0,0,0,0, static_cast<uint8_t>(i + 1)});
      buffers.push_back({&payloads[i], 0x100001000ull + 4096ull * i, 1});
    }
    iwx_prph_scratch_mem_desc_addr_array map{};
    DmaBuf table{reinterpret_cast<uint8_t *>(&map), 0x3000, sizeof(map)};
    const bool parsed = parse_pnvm(full, 0x44, 0x10d, sections, error) && sections.size() == 1;
    check(parsed && stage_pnvm(sections[0], full, true, buffers, table) && payloads[63] == 64 &&
          map.mem_descs[63] == buffers.back().pa, "PNVM stages all 64 wire-format addresses");
    --table.size;
    map.mem_descs[0] = 7;
    payloads[0] = 8;
    check(parsed && !stage_pnvm(sections[0], full, true, buffers, table) && map.mem_descs[0] == 7 &&
          payloads[0] == 8, "PNVM refuses a short address table before copying");
    tlv(full, IWX_UCODE_TLV_SEC_RT, {0,0,0,0, 65});
    check(!parse_pnvm(full, 0x44, 0x10d, sections, error), "PNVM rejects a 65th fragment");
  }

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
    check(queue_config_api(fw) == QueueConfigApi::V3 && fw.notif_version(IWX_LEGACY_GROUP, IWX_ALIVE) == 7 &&
          parse_pnvm(bytes, hr ? 0x46 : 0x47, hr ? 0x10a : 0x112, sections, error) &&
          !sections.empty() && sections.front().chunks.size() == 2 &&
          sections.front().size == (hr ? 1692u : 29956u), card.firmware.c_str());
  }
  for (const auto api : {83, 89}) {
    const std::string path = std::string(dir) + "/iwlwifi-ma-b0-gf-a0-" + std::to_string(api) + ".ucode";
    if (!fw.load(path, error)) { check(false, error.c_str()); continue; }
    const auto &runtime = fw.regular;
    std::printf("     %s: LMAC %zu, UMAC %zu, paging %zu, IML %zu bytes\n", fw.version.c_str(),
                runtime.lmac.size(), runtime.umac.size(), runtime.paging.size(), fw.iml_len);
    check(fw.has_ma_listener_api() == (api == 89), "MA listener checks the MAC, link, station, PHY and queue ABI");
    check(fw.version.rfind(std::to_string(api) + ".", 0) == 0 && runtime.lmac.size() == 15 &&
          runtime.umac.size() == (api == 89 ? 17 : 16) && runtime.paging.size() == (api == 89 ? 26 : 27) &&
          fw.iml_len == 13944 &&
          fw.has_capa(IWX_UCODE_TLV_CAPA_MLD_API_SUPPORT) && fw.has_capa(IWX_UCODE_TLV_CAPA_FRAGMENTED_PNVM_IMG) &&
          fw.has_capa(129) == (api == 89) &&
          queue_config_api(fw) == QueueConfigApi::V3 && fw.notif_version(IWX_LEGACY_GROUP, IWX_ALIVE) == 6 &&
          fw.cmd_version(IWX_LONG_GROUP, IWX_PHY_CONTEXT_CMD) == 4 &&
          fw.cmd_version(IWX_DATA_PATH_GROUP, IWX_RLC_CONFIG_CMD) == 2 &&
          fw.cmd_version(IWX_MAC_CONF_GROUP, 8) == 2 &&
          fw.cmd_version(IWX_LONG_GROUP, IWX_MAC_CONTEXT_CMD) == IWX_FW_CMD_VER_UNKNOWN, path.c_str());
    // Use the shipping staging function with host memory and synthetic device
    // addresses above 4 GiB. No physical pages or device handles are needed.
    std::vector<std::vector<uint8_t>> memory;
    std::vector<DmaBuf> held;
    iwx_context_info_dram dram{};
    uint64_t next_address = 0x100001000ull;
    const auto allocate = [&](size_t size, size_t alignment) -> DmaBuf {
      if (alignment != 4096 || !size) return {};
      memory.emplace_back(size);
      const auto address = next_address;
      next_address += (size + 4095) & ~uint64_t(4095);
      return {memory.back().data(), address, size};
    };
    const bool staged = stage_fw_image(runtime, dram, held, allocate);
    size_t idx = 0;
    const auto verify = [&](const std::vector<FwSection> &sections, const uint64_t (&slots)[IWX_MAX_DRAM_ENTRY]) {
      for (size_t i = 0; i < sections.size(); ++i, ++idx) {
        if (idx >= held.size() || slots[i] != held[idx].pa || slots[i] <= UINT32_MAX ||
            held[idx].size != sections[i].len || std::memcmp(held[idx].va, sections[i].data, sections[i].len))
          return false;
      }
      return std::all_of(slots + sections.size(), slots + IWX_MAX_DRAM_ENTRY, [](uint64_t addr) { return addr == 0; });
    };
    check(staged && verify(runtime.lmac, dram.lmac_img) && verify(runtime.umac, dram.umac_img) &&
          verify(runtime.paging, dram.virtual_img) && idx == held.size(),
          "real MA image staged byte-for-byte in all three 64-bit address tables");
    const auto loader = stage_fw_section({fw.iml, fw.iml_len}, allocate);
    check(loader && loader.pa > UINT32_MAX && loader.size == fw.iml_len &&
          !std::memcmp(loader.va, fw.iml, fw.iml_len), "real MA image loader staged byte-for-byte");
    iwx_context_info_dram partial{};
    held.clear();
    const bool accepted = stage_fw_image(runtime, partial, held, [&](size_t size, size_t align) {
      auto b = allocate(size, align);
      if (held.size() == runtime.lmac.size()) --b.size;
      return b;
    });
    check(!accepted && held.size() == runtime.lmac.size() && !partial.umac_img[0] && !partial.virtual_img[0],
          "short UMAC allocation stops staging before publishing its address");
  }
  // Replay the Dell's captured CSR pair through the actual card selector.
  const auto dell = cards::select(0x7e40, 0x441, 0x2010d000);
  const auto variant = ma::identify(0x7e40, 0x441, 0x2010d000);
  const std::string path = std::string(dir) + "/" + dell.pnvm;
  ok = !dell.known && dell.firmware == "iwlwifi-ma-b0-gf-a0-89.ucode" &&
       plat_read_file(path, bytes, error) && parse_pnvm(bytes, variant.mac, variant.rf, sections, error) &&
       sections.size() == 4 && pnvm_reservations(sections, true) == std::vector<size_t>{1656,12184};
  check(ok, "MA PNVM four hardware-matched SKUs and fragment lengths");
  if (ok) {
    const std::array<uint32_t,3> keys[] = {{0x610d1,0,0},{0x610d1,3,0},{0xa10d1,0,0},{0x510d1,0,0}};
    const size_t expected[] = {13660,13840,13584,13684};
    const auto decode_sku = [&](const std::array<uint32_t, 3> &key, uint16_t status) {
      record.status = status;
      std::memcpy(record.sku_id.data, key.data(), sizeof(record.sku_id.data));
      std::memcpy(alive_bytes.data(), &record, sizeof(record));
      return decode_alive(6, alive_bytes.data(), alive_bytes.size(), alive);
    };
    for (size_t i = 0; i < sections.size(); ++i) {
      const bool decoded = decode_sku(keys[i], IWX_ALIVE_STATUS_OK);
      const auto *section = alive.find_pnvm(sections);
      check(decoded && section == &sections[i] && section->size == expected[i], "ALIVE v6 selects exact MA PNVM SKU");
      if (!section || section->chunks.size() != 2) { check(false, "expected two PNVM fragments"); continue; }
      std::vector<uint8_t> first(1656), second(12184);
      std::vector<DmaBuf> buffers{{first.data(), 0x100001000ull, first.size()},
                                  {second.data(), 0x100002000ull, second.size()}};
      iwx_prph_scratch_mem_desc_addr_array map{};
      DmaBuf table{reinterpret_cast<uint8_t *>(&map), 0x100005000ull, sizeof(map)};
      const auto &a = section->chunks[0], &b = section->chunks[1];
      check(stage_pnvm(*section, bytes, true, buffers, table) &&
            map.mem_descs[0] == buffers[0].pa && map.mem_descs[1] == buffers[1].pa && !map.mem_descs[2] &&
            !std::memcmp(first.data(), bytes.data() + a.offset, a.size) &&
            !std::memcmp(second.data(), bytes.data() + b.offset, b.size), "selected real MA PNVM fragments match file");
    }
    check(decode_sku({0x610d1,0,1}, IWX_ALIVE_STATUS_OK) && !alive.find_pnvm(sections),
          "unknown third SKU word rejects PNVM");
    check(decode_sku(keys[0], 0) && !alive.find_pnvm(sections), "failed ALIVE with known SKU rejects PNVM");
    check(decode_sku({}, IWX_ALIVE_STATUS_OK) && !alive.find_pnvm(sections), "zero SKU rejects PNVM");
    check(decode_sku(keys[0], IWX_ALIVE_STATUS_OK) && alive.find_pnvm(sections) &&
          !decode_alive(6, alive_bytes.data(), alive_bytes.size() - 1, alive) &&
          !alive.find_pnvm(sections) && !alive.umac_error, "truncated ALIVE clears prior SKU and diagnostic pointers");
  }
  return failures;
}
