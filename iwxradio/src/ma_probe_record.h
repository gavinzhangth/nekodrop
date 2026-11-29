// SPDX-License-Identifier: GPL-2.0-only
// Windows probe record shared by the two diagnostic packages and their reader.
#pragma once
#include <devpropdef.h>
#include "ma_variant.h"

namespace ma {
constexpr DEVPROPKEY umdf_record_key =
    {{0x218b4f26, 0x2d50, 0x4dca, {0xab, 0x6c, 0xe4, 0x7f, 0xaa, 0x77, 0xa6, 0x04}}, 2};
constexpr unsigned csr_hw_rev = 0x28, csr_hw_rf_id = 0x9c;
constexpr unsigned probe_span = csr_hw_rf_id + sizeof(Word);

template<class Print>
auto format_record(Print print, wchar_t (&buffer)[384], long long timestamp, unsigned device,
                   unsigned subsystem, unsigned subvendor, unsigned revision,
                   unsigned long rev, unsigned long rf) {
  const auto v = identify(device, rev, rf);
  return print(buffer, sizeof(buffer) / sizeof(buffer[0]),
      L"v=1 time=%I64d pci=8086:%04x subsys=%04x%04x pciRev=%02x "
      L"CSR_HW_REV=0x%08lx CSR_HW_RF_ID=0x%08lx mac=%x macStep=%x "
      L"rf=%x rfStep=%x dash=%x flavor=%x cdb=%u jacket=%u source=csr status=%hs prefix=%hs offlineApi=%u",
      timestamp, device, subsystem, subvendor, revision, rev, rf, v.mac, v.mac_step, v.rf,
      v.rf_step, v.dash, v.flavor, unsigned(v.cdb), unsigned(v.jacket), v.status, v.prefix, v.offline_api);
}
}
