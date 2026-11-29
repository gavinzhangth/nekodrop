// SPDX-License-Identifier: GPL-2.0-only
// Fixed D0 sample for the opt-in Meteor Lake configuration of regproxy.
#define WIN32_NO_STATUS
#include <windows.h>
#undef WIN32_NO_STATUS
#include <ntstatus.h>
#include <wdf.h>
#include <strsafe.h>
#include "../../iwxradio/src/ma_probe_record.h"

extern "C" NTSTATUS MtlGetCsrResource(WDFDEVICE device, WDFCMRESLIST raw, WDFCMRESLIST translated,
                                      PHYSICAL_ADDRESS *start, SIZE_T *span) {
  // The first PnP hardware ID is the most specific ID on the PCI bus.
  constexpr wchar_t target[] = L"PCI\\VEN_8086&DEV_7E40&SUBSYS_40908086&REV_20";
  wchar_t ids[512]{};
  ULONG bytes = 0;
  NTSTATUS status = WdfDeviceQueryProperty(device, DevicePropertyHardwareID, sizeof(ids), ids, &bytes);
  if (!NT_SUCCESS(status)) return status;
  if (bytes < sizeof(target) || _wcsnicmp(ids, target, ARRAYSIZE(target)) != 0)
    return STATUS_NO_SUCH_DEVICE;

  const ULONG count = WdfCmResourceListGetCount(raw);
  if (count != WdfCmResourceListGetCount(translated)) return STATUS_DEVICE_CONFIGURATION_ERROR;
  bool found = false;
  for (ULONG i = 0; i < count; ++i) {
    const auto r = WdfCmResourceListGetDescriptor(raw, i);
    const auto t = WdfCmResourceListGetDescriptor(translated, i);
    if (!r || !t || r->Type != t->Type || r->Type == CmResourceTypeMemoryLarge ||
        r->Type == CmResourceTypePort) return STATUS_DEVICE_CONFIGURATION_ERROR;
    if (r->Type != CmResourceTypeMemory) continue;
    // This package targets a PCI function with a single CSR memory BAR.
    if (found || r->u.Memory.Length < 0x2000 || t->u.Memory.Length < 0x2000 ||
        !r->u.Memory.Start.QuadPart || !t->u.Memory.Start.QuadPart)
      return STATUS_DEVICE_CONFIGURATION_ERROR;
    *start = t->u.Memory.Start;
    found = true;
  }
  *span = ma::probe_span;
  return found ? STATUS_SUCCESS : STATUS_DEVICE_CONFIGURATION_ERROR;
}

extern "C" NTSTATUS MtlCapture(WDFDEVICE device, PVOID bar) {
  auto base = static_cast<PUCHAR>(bar);
  const ULONG rev = WDF_READ_REGISTER_ULONG(device, reinterpret_cast<PULONG>(base + ma::csr_hw_rev));
  const ULONG rf = WDF_READ_REGISTER_ULONG(device, reinterpret_cast<PULONG>(base + ma::csr_hw_rf_id));
  FILETIME time;
  GetSystemTimePreciseAsFileTime(&time);
  const auto stamp = (static_cast<LONGLONG>(time.dwHighDateTime) << 32) | time.dwLowDateTime;
  wchar_t buffer[384];
  if (FAILED(ma::format_record(StringCchPrintfW, buffer, stamp, 0x7e40, 0x4090, 0x8086, 0x20, rev, rf)))
    return STATUS_BUFFER_OVERFLOW;
  WDF_DEVICE_PROPERTY_DATA data;
  WDF_DEVICE_PROPERTY_DATA_INIT(&data, &ma::umdf_record_key);
  data.Flags = PLUGPLAY_PROPERTY_PERSISTENT;
  return WdfDeviceAssignProperty(device, &data, DEVPROP_TYPE_STRING,
                                 static_cast<ULONG>((wcslen(buffer) + 1) * sizeof(wchar_t)), buffer);
}
