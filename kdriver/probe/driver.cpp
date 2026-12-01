// SPDX-License-Identifier: GPL-2.0-only
// Isolated configuration of the wireless driver. This translation unit is
// the entire probe image. There is no user-controlled MMIO or radio HAL.
#include <ntddk.h>
#include <wdf.h>
#include <initguid.h>
#include "pci.h"
#include <ntstrsafe.h>
#include "ma_probe_record.h"

namespace {
constexpr ULONG kSpan = ma::probe_span;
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

NTSTATUS Prepare(WDFDEVICE device, WDFCMRESLIST raw, WDFCMRESLIST translated) {
  auto p = Context(device);
  PCI_COMMON_CONFIG pci{};
  NTSTATUS status = ma::ReadConfig(device, pci);
  if (!NT_SUCCESS(status)) return status;
  p->device = pci.DeviceID;
  p->subvendor = pci.u.type0.SubVendorID;
  p->subsystem = pci.u.type0.SubSystemID;
  p->pci_revision = pci.RevisionID;
  return ma::MapBar0(pci, raw, translated, kSpan, PAGE_READONLY, p->csr);
}

NTSTATUS Capture(WDFDEVICE device, WDF_POWER_DEVICE_STATE) {
  auto p = Context(device);
  if (!p->csr) return STATUS_DEVICE_NOT_READY;
  PCI_COMMON_CONFIG pci{};
  NTSTATUS status = ma::ReadConfig(device, pci);
  if (!NT_SUCCESS(status)) return status;
  if (!(pci.Command & PCI_ENABLE_MEMORY_SPACE) || pci.DeviceID != p->device ||
      pci.u.type0.SubSystemID != p->subsystem || pci.u.type0.SubVendorID != p->subvendor)
    return STATUS_DEVICE_NOT_READY;
  const ULONG rev = READ_REGISTER_ULONG(reinterpret_cast<PULONG>(p->csr + ma::csr_hw_rev));
  const ULONG rf = READ_REGISTER_ULONG(reinterpret_cast<PULONG>(p->csr + ma::csr_hw_rf_id));
  LARGE_INTEGER timestamp;
  KeQuerySystemTimePrecise(&timestamp);
  WCHAR buffer[384];
  status = ma::format_record(RtlStringCchPrintfW, buffer, timestamp.QuadPart, p->device,
                             p->subsystem, p->subvendor, p->pci_revision, rev, rf);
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
