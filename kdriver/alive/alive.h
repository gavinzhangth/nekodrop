// SPDX-License-Identifier: GPL-2.0-only
#pragma once

// Internal to the ALIVE diagnostic image. The only user-visible reply is text.
struct MtlAliveResult {
  unsigned revision, radio, version, length, status, sku[3];
  unsigned char payload[144]; // ALIVE v6
  unsigned pages;
  bool touched, master_stopped, success;
  char message[160];
};

void *MtlRunAlive(MtlAliveResult &result);
void MtlReleaseAlive(void *session);
