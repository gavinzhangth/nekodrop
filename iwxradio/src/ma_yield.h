// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "sta_tx_policy.h"
#include <cstdint>

namespace ma_yield {

/* Give AWDL one uninterrupted host TX hold while the AP rings drain.
 * PM=1 is already requested. Don't resume and refill the rings at every
 * 30 ms deadline, or force firmware power save with frames outstanding.
 * Limit a host-only turn to the duration of one Ma AP visit. */
constexpr uint64_t kVisitUS = 250000;
constexpr bool enabled(bool ma_gf, bool sta_yield, bool forced) {
  return ma_gf && sta_yield && !forced;
}

constexpr bool host_only(uint64_t now, uint64_t deadline, unsigned queued, unsigned aggregated) {
  return deadline && now >= deadline && (queued || aggregated);
}

/* One TAP producer and one radio consumer. Reserve room even for frames
 * already in the mailbox when a pause starts. Each frame handed to the
 * station can add at most one entry to its host queue. */
constexpr uint64_t tap_limit(uint64_t consumed, unsigned buffered) {
  return consumed + (buffered < sta_tx::kHostQueueLimit ? sta_tx::kHostQueueLimit - buffered : 0);
}

} // namespace ma_yield
