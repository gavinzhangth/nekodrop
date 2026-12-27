// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <cstdint>

namespace ma_yield {
/* Only reconsider a requested pause at the PM null frame deadline.
 * Until then the station queue still has time to drain. */
constexpr bool cancel_pending(bool ma_gf, bool forced, bool running, bool paused,
                              uint64_t now, uint64_t deadline, unsigned outstanding) {
  return ma_gf && !forced && running && paused && deadline && now >= deadline && outstanding;
}
} // namespace ma_yield
