// SPDX-License-Identifier: GPL-2.0-only
#include "plat.h"
#include "iwx.h"
#include "iwxreg.h"
#include <bcrypt.h>
#include <algorithm>
#include <cstring>

namespace {
// linux-firmware a1ebb5ad, verified before the TLV parser sees any bytes.
constexpr UCHAR image_hash[] = {
  0xfd,0x74,0x57,0x41,0xf4,0xb9,0xd7,0x22,0xcf,0xdc,0x31,0x37,0x47,0xf0,0x4b,0x43,
  0x75,0xc1,0xe3,0x03,0x70,0xb9,0x7d,0xe5,0x9e,0x2e,0x97,0x12,0xe1,0x51,0x82,0x2e
};
}

bool IwxDevice::capture_alive(MtlAliveResult &r, std::string &error) {
  if (!_proxy.open(error)) return false;
  r.revision = rd(IWX_CSR_HW_REV);
  r.radio = rd(IWX_CSR_HW_RF_ID);
  _hw_rev_raw = r.revision;
  _hw_rev = cards::legacy_hw_rev(r.revision);
  _hw_rf_id = r.radio;
  _card = cards::select(_proxy.device(), r.revision, r.radio);
  if (_proxy.vendor() != 0x8086 || _proxy.device() != 0x7e40 || _proxy.subsystem() != 0x4090 ||
      r.revision != 0x441 || r.radio != 0x2010d000 || _card.firmware != "iwlwifi-ma-b0-gf-a0-89.ucode") {
    error = "hardware differs from the recorded 7e40 ALIVE test target";
    return false;
  }
  std::vector<uint8_t> bytes;
  if (!plat_read_file(_card.firmware, bytes, error)) return false;
  UCHAR digest[sizeof(image_hash)];
  if (!NT_SUCCESS(BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, bytes.data(), static_cast<ULONG>(bytes.size()),
                             digest, sizeof(digest))) || std::memcmp(digest, image_hash, sizeof(digest))) {
    error = "firmware SHA-256 mismatch";
    return false;
  }
  if (!_fw.parse(std::move(bytes), error)) return false;
  if (_fw.notif_version(IWX_LEGACY_GROUP, IWX_ALIVE) != 6) {
    error = "firmware does not declare ALIVE v6";
    return false;
  }
  _integrated = _card.integrated;
  _opt.he80 = false;
  if (!alloc_rings(error)) return false;

  _capture = &r;
  r.touched = true;
  bool ok = start_hw();
  if (ok) ok = boot_to_alive(error);
  else error = "hardware start failed";
  _capture = nullptr;
  r.pages = static_cast<unsigned>(_dma.pages_used());
  r.status = _alive.status;
  std::copy(_alive.sku.begin(), _alive.sku.end(), r.sku);
  if (ok && _alive.sku == std::array<uint32_t, 3>{}) {
    error = "ALIVE contains no SKU";
    ok = false;
  }
  mask_interrupts();
  if (nic_lock()) {
    write_umac_prph(IWX_RFH_RXF_DMA_CFG_GEN3, 0);
    nic_unlock();
  }
  // MASTER_DISABLED covers all bus-master traffic. An inaccessible CSR or
  // timeout cannot acknowledge the stop. Never release the WDF buffers here.
  r.master_stopped = apm_stop() && !_proxy.failed();
  return ok && r.master_stopped;
}

void *MtlRunAlive(MtlAliveResult &result) {
  auto device = new IwxDevice([](const std::string &line) {
    DbgPrintEx(DPFLTR_IHVNETWORK_ID, DPFLTR_INFO_LEVEL, "nekodrop-alive: %s\n", line.c_str());
  });
  std::string error;
  result.success = device->capture_alive(result, error);
  if (result.touched && !result.master_stopped) error += " (bus master stop unconfirmed)";
  plat_snprintf(result.message, sizeof(result.message), "%s", error.empty() ? "ok" : error.c_str());
  return device;
}

void MtlReleaseAlive(void *session) { delete static_cast<IwxDevice *>(session); }
