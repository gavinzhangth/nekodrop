// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <ntddk.h>
#include <wdf.h>
#include <wdmguid.h>
#include "ma_variant.h"

namespace ma {
inline NTSTATUS ReadConfig(WDFDEVICE device, PCI_COMMON_CONFIG &pci) {
  BUS_INTERFACE_STANDARD bus{};
  NTSTATUS status = WdfFdoQueryForInterface(device, &GUID_BUS_INTERFACE_STANDARD,
      reinterpret_cast<PINTERFACE>(&bus), sizeof(bus), 1, nullptr);
  if (!NT_SUCCESS(status)) return status;
  ULONG bytes = bus.GetBusData(bus.Context, PCI_WHICHSPACE_CONFIG, &pci, 0, PCI_COMMON_HDR_LENGTH);
  bus.InterfaceDereference(bus.Context);
  if (bytes != PCI_COMMON_HDR_LENGTH || pci.VendorID != 0x8086 ||
      !ma::matches(pci.DeviceID) || (pci.HeaderType & 0x7f) != PCI_DEVICE_TYPE) return STATUS_NO_SUCH_DEVICE;
  return STATUS_SUCCESS;
}

inline NTSTATUS MapBar0(const PCI_COMMON_CONFIG &pci, WDFCMRESLIST raw, WDFCMRESLIST translated,
                        ULONG span, ULONG protect, PUCHAR &csr) {
  const ULONG bar = pci.u.type0.BaseAddresses[0];
  if ((bar & 1) || ((bar & 6) != 0 && (bar & 6) != 4)) return STATUS_DEVICE_CONFIGURATION_ERROR;
  ULONGLONG address = bar & ~0xfu;
  if ((bar & 6) == 4) address |= ULONGLONG(pci.u.type0.BaseAddresses[1]) << 32;
  if (!address || WdfCmResourceListGetCount(raw) != WdfCmResourceListGetCount(translated))
    return STATUS_DEVICE_CONFIGURATION_ERROR;
  for (ULONG i = 0; i < WdfCmResourceListGetCount(raw); ++i) {
    auto r = WdfCmResourceListGetDescriptor(raw, i);
    auto t = WdfCmResourceListGetDescriptor(translated, i);
    if (!r || !t || r->Type != CmResourceTypeMemory || t->Type != CmResourceTypeMemory ||
        ULONGLONG(r->u.Memory.Start.QuadPart) != address ||
        r->u.Memory.Length < span || t->u.Memory.Length < span) continue;
    csr = static_cast<PUCHAR>(MmMapIoSpaceEx(t->u.Memory.Start, span, protect | PAGE_NOCACHE));
    return csr ? STATUS_SUCCESS : STATUS_INSUFFICIENT_RESOURCES;
  }
  return STATUS_DEVICE_CONFIGURATION_ERROR;
}
} // namespace ma
