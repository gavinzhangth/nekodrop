// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "../src/ma_yield.h"
#include "sta_yield.h"
#include "wifi_sta.h"

// Drive the real station queue and timers without an adapter or a TAP device.
struct MaYieldTest final : StaDevice {
  StaParams params{};
  unsigned pm_on = 0, pm_off = 0, pauses = 0, sent = 0, room = 0;
  bool ordered = true;

  bool sta_join(const StaParams &) override { return true; }
  bool sta_associated(uint16_t, uint8_t) override { return true; }
  void sta_join_update(const StaParams &) override {}
  bool sta_set_key(bool, unsigned, const uint8_t *) override { return true; }
  bool sta_set_mfp(bool) override { return true; }
  bool sta_set_igtk(unsigned, const uint8_t *, uint64_t) override { return true; }
  bool sta_rate_control() override { return true; }
  bool sta_tlc() const override { return false; }
  bool sta_add_rx_ba(unsigned, uint16_t, uint16_t) override { return true; }
  bool sta_remove_rx_ba(unsigned) override { return true; }
  void sta_leave() override {}
  const StaParams &sta_params() const override { return params; }
  bool sta_tx_has_room() const override { return room != 0; }
  bool sta_tx_reports_room() const override { return true; }
  bool sta_pause(bool on) override {
    if (on) ++pauses;
    return true;
  }
  int sta_transmit(const uint8_t *f, size_t len, const TxRate &, bool) override {
    if (len == 24 && f[0] == 0x48) {
      if (f[1] & 0x10) ++pm_on;
      else ++pm_off;
      return 0;
    }
    // First two payload bytes after the non-QoS header and LLC/SNAP.
    if (!room || len < 34 || f[0] != 8 || (unsigned(f[32]) << 8 | f[33]) != sent) {
      ordered = false;
      return -1;
    }
    --room;
    ++sent;
    return 0;
  }

  bool run(unsigned drain_ms, bool ma_gf, bool forced) {
    using sta_yield::Action;
    const bool guard = ma_yield::enabled(ma_gf, true, forced);
    WifiStation sta(*this, [](const std::string &) {});
    sta._state = WifiStation::State::Running;
    sta_yield::Controller y;
    y.visit_us = y.min_back_us = ma_yield::kVisitUS;
    constexpr uint64_t start = 1000000;
    y.tick(start - 100000, 0, true);
    sta.tick(start);
    if (y.tick(start, 16, true) != Action::Pause || !sta.set_yield(true)) return false;

    // A mailbox full of TAP frames is already in flight when PM=1 goes out.
    const auto posted = ma_yield::tap_limit(0, 0);
    unsigned consumed = 0;
    for (unsigned ms = 1; ms <= 300; ++ms) {
      const auto now = start + ms * 1000;
      const unsigned pending = ms < drain_ms ? 49 : 0;
      const bool host = guard && ma_yield::host_only(now, sta.pending_yield_deadline(), pending, 0);
      if (ms % 100 == 0) {
        y.max_pause_us = host ? ma_yield::kVisitUS : 10000000;
        if (y.tick(now, 16 + ms, true) == Action::Resume && !sta.set_yield(false)) return false;
      }
      sta.tick(now, host);
      if (ms < 300 && (!sta.yielded() || !y.paused || y.visiting(now))) return false;
      if (pauses != unsigned(ms >= 30 && (!guard || !pending))) return false;
      for (unsigned j = 0; j < 8 && consumed < posted; ++j) {
        uint8_t eth[64]{};
        eth[0] = 2;
        eth[12] = 8;
        eth[14] = static_cast<uint8_t>(consumed >> 8);
        eth[15] = static_cast<uint8_t>(consumed);
        sta.on_ethernet(eth, sizeof(eth));
        ++consumed;
      }
      if (ma_yield::tap_limit(consumed, sta.tx_wait_queued()) != posted) return false;
    }
    // Still busy at the first visit? Resume normally without a firmware
    // pause, then check that a drained next request commits at 30 ms.
    const bool still_busy = guard && drain_ms > 300;
    if (y.visiting(start + 300000) != still_busy || sta.yielded() == still_busy) return false;
    if (sta.yielded() && !sta.set_yield(false)) return false;
    if (pm_on != 1 || pm_off != 1 || sent || sta.tx_wait_queued() != posted) return false;
    for (unsigned i = 0; i < posted; i += 16) {
      room = 16;
      sta.flush_tx();
      if (!ordered || ma_yield::tap_limit(consumed, sta.tx_wait_queued()) != posted + sent) return false;
    }
    if (sent != posted || sta.yield_dropped() || sta.tx_wait_dropped()) return false;
    if (still_busy) {
      const auto retry = start + 600000;
      sta.tick(retry);
      if (y.tick(retry, 500, true) != Action::Pause || !sta.set_yield(true)) return false;
      sta.tick(retry + 30000, ma_yield::host_only(retry + 30000, sta.pending_yield_deadline(), 0, 0));
      if (pauses != 1 || !sta.set_yield(false)) return false;
    }
    return true;
  }
};
