// SPDX-License-Identifier: GPL-2.0-only
#include <ntddk.h>
#include <wdf.h>
#include <initguid.h>
#include "../probe/pci.h"
#include <ntstrsafe.h>
#include "../kplat_glue.h"
#include "alive.h"

namespace {
constexpr ULONG span = 0x4000;
constexpr ULONG run = CTL_CODE(FILE_DEVICE_UNKNOWN, 0x800, METHOD_BUFFERED, FILE_READ_DATA | FILE_WRITE_DATA);
struct Device {
  PUCHAR bar;
  WDFDMAENABLER dma;
  void *session;
  bool attempted;
  MtlAliveResult result;
};
WDF_DECLARE_CONTEXT_TYPE_WITH_NAME(Device, Context)
EVT_WDF_DEVICE_PREPARE_HARDWARE Prepare;
EVT_WDF_DEVICE_RELEASE_HARDWARE Release;
EVT_WDF_IO_QUEUE_IO_DEVICE_CONTROL Control;
EVT_WDF_DRIVER_DEVICE_ADD Add;
EVT_WDF_DRIVER_UNLOAD Unload;

bool Target(const PCI_COMMON_CONFIG &pci) {
  return pci.DeviceID == 0x7e40 && pci.RevisionID == 0x20 &&
         pci.u.type0.SubSystemID == 0x4090 && pci.u.type0.SubVendorID == 0x8086;
}

NTSTATUS Prepare(WDFDEVICE device, WDFCMRESLIST raw, WDFCMRESLIST translated) {
  auto p = Context(device);
  PCI_COMMON_CONFIG pci{};
  NTSTATUS status = ma::ReadConfig(device, pci);
  if (!NT_SUCCESS(status)) return status;
  if (!Target(pci)) return STATUS_NO_SUCH_DEVICE;
  status = ma::MapBar0(pci, raw, translated, span, PAGE_READWRITE, p->bar);
  if (!NT_SUCCESS(status)) return status;
  NekoGlueSetCard(p->bar, span, pci.VendorID, pci.DeviceID, pci.u.type0.SubSystemID, p->dma);
  return STATUS_SUCCESS;
}

NTSTATUS Release(WDFDEVICE device, WDFCMRESLIST) {
  // WDF calls ReleaseHardware after power-down or physical removal. This is
  // the sole owner of the DMA mappings, including after an unconfirmed stop.
  auto p = Context(device);
  MtlReleaseAlive(p->session);
  p->session = nullptr;
  p->result = {};
  NekoGlueSetCard(nullptr, 0, 0, 0, 0, nullptr);
  if (p->bar) { MmUnmapIoSpace(p->bar, span); p->bar = nullptr; }
  return STATUS_SUCCESS;
}

void Control(WDFQUEUE queue, WDFREQUEST request, size_t outBytes, size_t inBytes, ULONG code) {
  if (code != run || inBytes || outBytes < 1024) {
    WdfRequestComplete(request, STATUS_INVALID_PARAMETER);
    return;
  }
  char *text;
  NTSTATUS status = WdfRequestRetrieveOutputBuffer(request, 1024, reinterpret_cast<PVOID *>(&text), nullptr);
  if (!NT_SUCCESS(status)) { WdfRequestComplete(request, status); return; }
  const auto device = WdfIoQueueGetDevice(queue);
  auto p = Context(device);
  if (p->attempted) { WdfRequestComplete(request, STATUS_DEVICE_BUSY); return; }
  PCI_COMMON_CONFIG pci{};
  status = ma::ReadConfig(device, pci);
  constexpr ULONG required = PCI_ENABLE_MEMORY_SPACE | PCI_ENABLE_BUS_MASTER;
  if (!NT_SUCCESS(status) || !Target(pci) || (pci.Command & required) != required || !p->bar) {
    WdfRequestComplete(request, STATUS_DEVICE_NOT_READY);
    return;
  }
  p->attempted = true;
  p->session = MtlRunAlive(p->result);
  const auto &r = p->result;
  char raw[sizeof(r.payload) * 2 + 1] = {};
  if (r.length == sizeof(r.payload)) {
    constexpr char digits[] = "0123456789abcdef";
    for (ULONG i = 0; i < sizeof(r.payload); ++i) {
      raw[2*i] = digits[r.payload[i] >> 4];
      raw[2*i+1] = digits[r.payload[i] & 15];
    }
  }
  status = RtlStringCbPrintfA(text, 1024,
      "v=1 rev=%08x rf=%08x ok=%u hwTouched=%u masterStopped=%u dmaPages=%u "
      "aliveVer=%u len=%u status=%04x sku=%08x/%08x/%08x raw=%s detail=%s",
      r.revision, r.radio, unsigned(r.success), unsigned(r.touched), unsigned(r.master_stopped),
      r.pages, r.version, r.length, r.status, r.sku[0], r.sku[1], r.sku[2], raw, r.message);
  WdfRequestCompleteWithInformation(request, status, NT_SUCCESS(status) ? strlen(text) : 0);
}

NTSTATUS Add(WDFDRIVER, PWDFDEVICE_INIT init) {
  DECLARE_CONST_UNICODE_STRING(name, L"\\Device\\NekodropMtlAlive");
  DECLARE_CONST_UNICODE_STRING(link, L"\\DosDevices\\Global\\NekodropMtlAlive");
  DECLARE_CONST_UNICODE_STRING(security, L"D:P(A;;GA;;;SY)(A;;GA;;;BA)");
  NTSTATUS status = WdfDeviceInitAssignName(init, &name);
  if (!NT_SUCCESS(status)) return status;
  status = WdfDeviceInitAssignSDDLString(init, &security);
  if (!NT_SUCCESS(status)) return status;
  WdfDeviceInitSetCharacteristics(init, FILE_DEVICE_SECURE_OPEN, TRUE);
  WDF_PNPPOWER_EVENT_CALLBACKS callbacks;
  WDF_PNPPOWER_EVENT_CALLBACKS_INIT(&callbacks);
  callbacks.EvtDevicePrepareHardware = Prepare;
  callbacks.EvtDeviceReleaseHardware = Release;
  WdfDeviceInitSetPnpPowerEventCallbacks(init, &callbacks);
  WDF_OBJECT_ATTRIBUTES attrs;
  WDF_OBJECT_ATTRIBUTES_INIT_CONTEXT_TYPE(&attrs, Device);
  attrs.ExecutionLevel = WdfExecutionLevelPassive;
  WDFDEVICE device;
  status = WdfDeviceCreate(&init, &attrs, &device);
  if (!NT_SUCCESS(status)) return status;
  WDF_DMA_ENABLER_CONFIG dma;
  WDF_DMA_ENABLER_CONFIG_INIT(&dma, WdfDmaProfileScatterGather64Duplex, 64 * 1024);
  status = WdfDmaEnablerCreate(device, &dma, WDF_NO_OBJECT_ATTRIBUTES, &Context(device)->dma);
  if (!NT_SUCCESS(status)) return status;
  WDF_IO_QUEUE_CONFIG queue;
  WDF_IO_QUEUE_CONFIG_INIT_DEFAULT_QUEUE(&queue, WdfIoQueueDispatchSequential);
  queue.PowerManaged = WdfTrue;
  queue.EvtIoDeviceControl = Control;
  status = WdfIoQueueCreate(device, &queue, WDF_NO_OBJECT_ATTRIBUTES, nullptr);
  return NT_SUCCESS(status) ? WdfDeviceCreateSymbolicLink(device, &link) : status;
}

void Unload(WDFDRIVER) { NekoGlueFreeDriverPath(); }
}

extern "C" DRIVER_INITIALIZE DriverEntry;
extern "C" NTSTATUS DriverEntry(PDRIVER_OBJECT driver, PUNICODE_STRING path) {
  WDF_DRIVER_CONFIG config;
  WDF_DRIVER_CONFIG_INIT(&config, Add);
  config.EvtDriverUnload = Unload;
  NTSTATUS status = WdfDriverCreate(driver, path, WDF_NO_OBJECT_ATTRIBUTES, &config, WDF_NO_HANDLE);
  if (NT_SUCCESS(status)) NekoGlueSetDriverPath(driver);
  return status;
}
