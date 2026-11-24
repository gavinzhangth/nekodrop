// SPDX-License-Identifier: GPL-2.0-only
#include "fw.h"

#include "plat.h"

#include <cstdio>
#include <cstring>
#include <utility>

#include "iwxreg.h"

namespace {

uint32_t u32_at(const uint8_t *p) {
  uint32_t v;
  std::memcpy(&v, p, 4);
  return v;
}

/* Consume one aligned TLV or report its file offset. Both the published
 * ucode and PNVM use this framing. Check padding before exposing the body. */
bool next_tlv(const std::vector<uint8_t> &raw, size_t &pos, uint32_t &type,
              const uint8_t *&body, size_t &size, std::string &error) {
  const size_t start = pos;
  if (raw.size() - pos >= 8) {
    type = u32_at(raw.data() + pos);
    size = u32_at(raw.data() + pos + 4);
    pos += 8;
    const size_t padding = (4 - (size & 3)) & 3;
    const size_t left = raw.size() - pos;
    if (size <= left && padding <= left - size) {
      body = raw.data() + pos;
      pos += size + padding;
      return true;
    }
  }
  error = "truncated TLV at byte " + std::to_string(start);
  return false;
}

std::string version_string(uint32_t major, uint32_t minor, uint32_t api) {
  char buf[64];
  if (major >= 35)
    plat_snprintf(buf, sizeof(buf), "%u.%08x.%u", major, minor, api);
  else
    plat_snprintf(buf, sizeof(buf), "%u.%u.%u", major, minor, api);
  return buf;
}

} // namespace

bool Firmware::has_api(unsigned bit) const {
  return bit < sizeof(ucode_api) * 8 && isset_u8(ucode_api, bit);
}

bool Firmware::has_capa(unsigned bit) const {
  return bit < sizeof(capa) * 8 && isset_u8(capa, bit);
}

uint8_t Firmware::cmd_version(uint8_t group, uint8_t cmd) const {
  for (const auto &v : cmd_versions)
    if (v.group == group && v.cmd == cmd) return v.cmd_ver;
  return IWX_FW_CMD_VER_UNKNOWN;
}

bool Firmware::load(const std::string &path, std::string &error) {
  std::vector<uint8_t> bytes;
  return plat_read_file(path, bytes, error) && parse(std::move(bytes), error);
}

bool Firmware::parse(std::vector<uint8_t> bytes, std::string &error) {
  Firmware next;
  next.raw = std::move(bytes);
  if (!next.parse_image(error)) return false;
  *this = std::move(next);
  return true;
}

uint8_t Firmware::notif_version(uint8_t group, uint8_t cmd) const {
  for (const auto &v : cmd_versions)
    if (v.group == group && v.cmd == cmd) return v.notif_ver;
  return IWX_FW_CMD_VER_UNKNOWN;
}

bool Firmware::parse_image(std::string &error) {
  if (raw.size() < sizeof(iwx_tlv_ucode_header)) {
    error = "firmware file too short";
    return false;
  }
  const auto *hdr = reinterpret_cast<const iwx_tlv_ucode_header *>(raw.data());
  if (u32_at(raw.data()) != 0 || le32toh(hdr->magic) != IWX_TLV_UCODE_MAGIC) {
    error = "not an iwlwifi TLV firmware file";
    return false;
  }
  version = version_string(IWX_UCODE_MAJOR(le32toh(hdr->ver)), IWX_UCODE_MINOR(le32toh(hdr->ver)),
                           IWX_UCODE_API(le32toh(hdr->ver)));
  size_t pos = sizeof(*hdr);
  while (pos < raw.size()) {
    const uint8_t *data;
    size_t tlv_len;
    uint32_t type;
    if (!next_tlv(raw, pos, type, data, tlv_len, error)) return false;
    switch (type) {
    case IWX_UCODE_TLV_SEC_RT:
      if (tlv_len < 4) {
        error = "short firmware section";
        return false;
      }
      regular.push_back({u32_at(data), data + 4, tlv_len - 4});
      break;
    case IWX_UCODE_TLV_PHY_SKU:
      if (tlv_len == 4) phy_config = u32_at(data);
      break;
    case IWX_UCODE_TLV_DEF_CALIB:
      if (tlv_len == 12 && u32_at(data) == IWX_UCODE_TYPE_REGULAR) {
        calib_flow_trigger = u32_at(data + 4);
        calib_event_trigger = u32_at(data + 8);
      }
      break;
    case IWX_UCODE_TLV_API_CHANGES_SET:
      if (tlv_len == sizeof(iwx_ucode_api)) {
        const uint32_t idx = u32_at(data), flags = u32_at(data + 4);
        for (unsigned i = 0; i < 32; i++)
          if (idx < sizeof(ucode_api) / 4 && ((flags >> i) & 1))
            setbit_u8(ucode_api, i + 32 * idx);
      }
      break;
    case IWX_UCODE_TLV_ENABLED_CAPABILITIES:
      if (tlv_len == sizeof(iwx_ucode_capa)) {
        const uint32_t idx = u32_at(data), flags = u32_at(data + 4);
        for (unsigned i = 0; i < 32; i++)
          if (idx < sizeof(capa) / 4 && ((flags >> i) & 1))
            setbit_u8(capa, i + 32 * idx);
      }
      break;
    case IWX_UCODE_TLV_FW_VERSION:
      if (tlv_len == 12)
        version = version_string(u32_at(data), u32_at(data + 4), u32_at(data + 8));
      break;
    case IWX_UCODE_TLV_IML:
      iml = data;
      iml_len = tlv_len;
      break;
    case IWX_UCODE_TLV_CMD_VERSIONS:
      if (tlv_len % 4) {
        error = "partial firmware command-version entry";
        return false;
      }
      cmd_versions.clear();
      for (size_t off = 0; off + 4 <= tlv_len; off += 4)
        cmd_versions.push_back({data[off], data[off + 1], data[off + 2], data[off + 3]});
      break;
    default:
      break;
    }
  }
  if (regular.empty()) {
    error = "firmware has no runtime image";
    return false;
  }
  return true;
}

bool parse_pnvm(const std::vector<uint8_t> &raw, uint32_t mac, uint32_t rf,
                std::vector<PnvmSection> &sections, std::string &error) {
  std::vector<PnvmSection> result;
  PnvmSection block;
  bool have_sku = false, match = false;
  size_t pos = 0;
  while (pos < raw.size()) {
    const uint8_t *data;
    size_t size;
    uint32_t type;
    if (!next_tlv(raw, pos, type, data, size, error)) return false;
    if (type == IWX_UCODE_TLV_PNVM_SKU) {
      if (size != 12) { error = "invalid PNVM SKU length"; return false; }
      if (match && block.size) result.push_back(std::move(block));
      block = {};
      for (size_t i = 0; i < 3; ++i) block.sku[i] = u32_at(data + 4 * i);
      have_sku = true;
      match = false;
    } else if (have_sku && type == IWX_UCODE_TLV_HW_TYPE) {
      if (size < 4) { error = "short PNVM hardware type"; return false; }
      const uint32_t hw = u32_at(data);
      match = match || ((hw & 0xffff) == mac && (hw >> 16) == rf);
    } else if (have_sku && (type == IWX_UCODE_TLV_SEC_RT || type == 7 /* MEM_DESC */)) {
      size_t header = type == IWX_UCODE_TLV_SEC_RT ? 4 : 8;
      if (size < header) { error = "short PNVM payload"; return false; }
      if (type == IWX_UCODE_TLV_SEC_RT && u32_at(data) == 0xddddeeee) continue;
      if (header == 8 && u32_at(data + 4) != size - header) {
        error = "invalid PNVM memory descriptor length";
        return false;
      }
      if (size == header || block.chunks.size() == kPnvmMaxChunks) {
        error = "empty PNVM payload or too many chunks";
        return false;
      }
      block.chunks.push_back({static_cast<size_t>(data - raw.data()) + header, size - header});
      block.size += size - header;
    }
  }
  if (!have_sku) { error = "PNVM has no SKU"; return false; }
  if (match && block.size) result.push_back(std::move(block));
  sections = std::move(result);
  return true;
}
