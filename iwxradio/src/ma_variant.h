// SPDX-License-Identifier: GPL-2.0-only
// MA PCI probe and firmware prefix rules shared by both probes and the radio.
#pragma once

namespace ma {
using Word = unsigned int;
static_assert(sizeof(Word) == 4, "CSR values are 32 bits");
constexpr bool matches(Word device) { return device == 0x7e40 || device == 0x2729; }
constexpr char step_letter(unsigned step) {
  return step == 15 ? 'z' : step == 14 ? 'a' : static_cast<char>('a' + step);
}

// Values captured together by an owner with NIC access. The CSR-only
// driver deliberately cannot obtain these indirect registers.
struct CrfSnapshot { Word crf, wfpm; };
struct Variant {
  const char *status = "invalid-read";
  char prefix[24]{};
  Word mac, mac_step, effective_rf, rf, rf_step, dash, flavor;
  bool cdb, jacket, from_crf;
  unsigned offline_api;

  void decode_rf(Word id) {
    effective_rf = id;
    rf = (id >> 12) & 0xfff;
    rf_step = (id >> 8) & 15;
    dash = (id >> 4) & 15;
    flavor = id & 15;
    cdb = (id & (1u << 28)) != 0;
    jacket = (id & (1u << 29)) != 0;
  }
};

inline unsigned crf_type(unsigned crf) {
  switch (crf & 0xfff) {
  case 0x201: return 0x108;
  case 0x202: return 0x105;
  case 0x501: return 0x10c;
  case 0x504: case 0x503: return 0x10a;
  case 0x410: return 0x10d;
  case 0x910: return 0x112;
  case 0xa10: return 0x113;
  case 0xa30: return 0x114;
  default: return 0;
  }
}

inline Variant identify(unsigned device, Word revision, Word raw_rf,
                        const CrfSnapshot *otp = nullptr) {
  Variant v{};
  v.mac = (revision >> 4) & 0xfff;
  v.mac_step = revision & 15;
  v.effective_rf = raw_rf;
  if (!matches(device)) { v.status = "wrong-pci-id"; return v; }
  if (raw_rf == ~0u) return v;
  v.decode_rf(raw_rf);
  if (!revision || revision == ~0u) return v;
  if (v.mac != 0x44) { v.status = "unexpected-mac"; return v; }
  if (!v.rf) {
    if (!otp) { v.status = "needs-crf"; return v; }
    unsigned type = crf_type(otp->crf);
    if (!type || otp->wfpm == ~0u) { v.status = "unknown-crf"; return v; }
    const bool cdb = (otp->crf & (1u << 19)) || (otp->wfpm & 0x10);
    v.decode_rf((type << 12) | (((otp->crf >> 24) & 15) << 8) | (Word(cdb) << 28));
    v.from_crf = true;
  }
  const char *radio;
  char rf_letter = step_letter(v.rf_step);
  switch (v.rf) {
  case 0x105: case 0x108: radio = "jf"; rf_letter = 'b'; break;
  case 0x10a: case 0x10c: radio = "hr"; rf_letter = 'b'; break;
  case 0x10d: radio = "gf"; rf_letter = 'a'; break;
  case 0x112: radio = "fm"; break;
  case 0x113: radio = "wh"; break;
  case 0x114: radio = "pe"; break;
  default: v.status = "unknown-rf"; return v;
  }
  char *p = v.prefix;
  for (const char *s = "iwlwifi-ma-"; *s; ++s) *p++ = *s;
  *p++ = step_letter(v.mac_step);
  *p++ = '0';
  *p++ = '-';
  *p++ = radio[0];
  *p++ = radio[1];
  if (v.cdb) *p++ = '4';
  *p++ = '-';
  *p++ = rf_letter;
  *p++ = '0';
  *p = 0;
  // A prefix describes the silicon. Only grant profiles exercised by our
  // transport/firmware tests. TC aliases A in filenames but remains step 14.
  if (v.mac_step == 1 && v.rf == 0x10d && !v.cdb) v.offline_api = 89;
  v.status = v.offline_api ? "offline-candidate" : "no-tested-profile";
  return v;
}
} // namespace ma
