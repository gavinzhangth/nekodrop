// SPDX-License-Identifier: GPL-2.0-only
// Isolated configuration of the wireless driver. This translation unit is
// the entire probe image. There is no user-controlled MMIO or radio HAL.
#include <ntddk.h>
#include <wdf.h>
#include <initguid.h>
#include <wdmguid.h>
#include <ntstrsafe.h>
#include "ma_variant.h"

namespace {
constexpr ULONG kHwRev = 0x28, kHwRfId = 0x9c, kSpan = kHwRfId + sizeof(ULONG);
struct Probe {
  PUCHAR csr;
  USHORT device, subvendor, subsystem;
  UCHAR pci_revision;
};
WDF_DECLARE_CONTEXT_TYPE_WITH_NAME(Probe, Context)
EVT_WDF_DEVICE_PREPARE_HARDWARE Prepare;
EVT_WDF_DEVICE_RELEASE_HARDWARE Release;
EVT_WDF_DEVICE_D0_ENTRY Capture;
EVT_WDF_DRIVER_DEVICE_ADD Add;

NTSTATUS ReadConfig(WDFDEVICE device, PCI_COMMON_CONFIG &pci) {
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

NTSTATUS Prepare(WDFDEVICE device, WDFCMRESLIST raw, WDFCMRESLIST translated) {
  auto p = Context(device);
  PCI_COMMON_CONFIG pci{};
  NTSTATUS status = ReadConfig(device, pci);
  if (!NT_SUCCESS(status)) return status;
  p->device = pci.DeviceID;
  p->subvendor = pci.u.type0.SubVendorID;
  p->subsystem = pci.u.type0.SubSystemID;
  p->pci_revision = pci.RevisionID;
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
        r->u.Memory.Length < kSpan || t->u.Memory.Length < kSpan) continue;
    p->csr = static_cast<PUCHAR>(MmMapIoSpaceEx(t->u.Memory.Start, kSpan, PAGE_READONLY | PAGE_NOCACHE));
    return p->csr ? STATUS_SUCCESS : STATUS_INSUFFICIENT_RESOURCES;
  }
  return STATUS_DEVICE_CONFIGURATION_ERROR;
}

NTSTATUS Capture(WDFDEVICE device, WDF_POWER_DEVICE_STATE) {
  auto p = Context(device);
  if (!p->csr) return STATUS_DEVICE_NOT_READY;
  PCI_COMMON_CONFIG pci{};
  NTSTATUS status = ReadConfig(device, pci);
  if (!NT_SUCCESS(status)) return status;
  if (!(pci.Command & PCI_ENABLE_MEMORY_SPACE) || pci.DeviceID != p->device ||
      pci.u.type0.SubSystemID != p->subsystem || pci.u.type0.SubVendorID != p->subvendor)
    return STATUS_DEVICE_NOT_READY;
  const ULONG rev = READ_REGISTER_ULONG(reinterpret_cast<PULONG>(p->csr + kHwRev));
  const ULONG rf = READ_REGISTER_ULONG(reinterpret_cast<PULONG>(p->csr + kHwRfId));
  const auto v = ma::identify(p->device, rev, rf);
  LARGE_INTEGER timestamp;
  KeQuerySystemTimePrecise(&timestamp);
  WCHAR buffer[384];
  status = RtlStringCchPrintfW(buffer, RTL_NUMBER_OF(buffer),
      L"v=1 time=%I64d pci=8086:%04x subsys=%04x%04x pciRev=%02x "
      L"CSR_HW_REV=0x%08lx CSR_HW_RF_ID=0x%08lx mac=%x macStep=%x "
      L"rf=%x rfStep=%x dash=%x flavor=%x cdb=%u jacket=%u source=csr status=%S prefix=%S offlineApi=%u",
      timestamp.QuadPart, p->device, p->subsystem, p->subvendor, p->pci_revision, rev, rf,
      v.mac, v.mac_step, v.rf, v.rf_step, v.dash, v.flavor, unsigned(v.cdb), unsigned(v.jacket),
      v.status, v.prefix, v.offline_api);
  if (!NT_SUCCESS(status)) return status;
  WDFKEY key;
  status = WdfDeviceOpenRegistryKey(device, PLUGPLAY_REGKEY_DEVICE, KEY_SET_VALUE, WDF_NO_OBJECT_ATTRIBUTES, &key);
  if (!NT_SUCCESS(status)) return status;
  DECLARE_CONST_UNICODE_STRING(name, L"NekodropMtlProbeV1");
  UNICODE_STRING report;
  RtlInitUnicodeString(&report, buffer);
  status = WdfRegistryAssignUnicodeString(key, &name, &report);
  WdfRegistryClose(key);
  return status;
}

NTSTATUS Release(WDFDEVICE device, WDFCMRESLIST) {
  auto p = Context(device);
  if (p->csr) { MmUnmapIoSpace(p->csr, kSpan); p->csr = nullptr; }
  return STATUS_SUCCESS;
}

NTSTATUS Add(WDFDRIVER, PWDFDEVICE_INIT init) {
  WDF_PNPPOWER_EVENT_CALLBACKS callbacks;
  WDF_PNPPOWER_EVENT_CALLBACKS_INIT(&callbacks);
  callbacks.EvtDevicePrepareHardware = Prepare;
  callbacks.EvtDeviceD0Entry = Capture;
  callbacks.EvtDeviceReleaseHardware = Release;
  WdfDeviceInitSetPnpPowerEventCallbacks(init, &callbacks);
  WDF_OBJECT_ATTRIBUTES attrs;
  WDF_OBJECT_ATTRIBUTES_INIT_CONTEXT_TYPE(&attrs, Probe);
  attrs.ExecutionLevel = WdfExecutionLevelPassive;
  WDFDEVICE device;
  return WdfDeviceCreate(&init, &attrs, &device);
}
} // namespace

extern "C" DRIVER_INITIALIZE DriverEntry;
extern "C" NTSTATUS DriverEntry(PDRIVER_OBJECT driver, PUNICODE_STRING path) {
  WDF_DRIVER_CONFIG config;
  WDF_DRIVER_CONFIG_INIT(&config, Add);
  return WdfDriverCreate(driver, path, WDF_NO_OBJECT_ATTRIBUTES, &config, WDF_NO_HANDLE);
}
