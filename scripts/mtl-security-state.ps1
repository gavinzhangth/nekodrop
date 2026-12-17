# Read-only. CI options describe the running kernel, independently of BCD.
[CmdletBinding()]
param([switch]$CodeIntegrityOnly)
$ErrorActionPreference = 'Stop'
if (!('MtlKernelCI' -as [type])) {
  Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class MtlKernelCI {
  [StructLayout(LayoutKind.Sequential)]
  struct Information { public uint Length, Options; }
  [DllImport("ntdll.dll")]
  static extern int NtQuerySystemInformation(int kind, ref Information info, uint length, out uint returned);
  public static uint Read() {
    var info = new Information { Length = 8 };
    uint returned;
    int status = NtQuerySystemInformation(103, ref info, 8, out returned);
    if (status != 0 || returned != 8 || info.Length != 8)
      throw new InvalidOperationException("SystemCodeIntegrityInformation: 0x" + status.ToString("X8"));
    return info.Options;
  }
}
'@
}
$flags = [MtlKernelCI]::Read()
$state = [ordered]@{
  CodeIntegrityOptions = '0x{0:X}' -f $flags
  KernelCodeIntegrity = [bool]($flags -band 1)
  RuntimeTestSigning = [bool]($flags -band 2)
  HvciKernelMode = [bool]($flags -band 0x400)
}
if (!$CodeIntegrityOnly) {
  try { $state.SecureBoot = Confirm-SecureBootUEFI } catch { $state.SecureBoot = "Unknown: $_" }
  try {
    $volume = Get-BitLockerVolume -MountPoint $env:SystemDrive
    $state.BitLocker = $volume | Select-Object MountPoint,VolumeStatus,ProtectionStatus,EncryptionPercentage
  } catch { $state.BitLocker = "Unknown: $_" }
  try {
    $guard = Get-CimInstance -Namespace root/Microsoft/Windows/DeviceGuard -ClassName Win32_DeviceGuard
    $state.DmaProtectionAvailable = $guard.AvailableSecurityProperties -contains 3
    $state.VbsStatus = $guard.VirtualizationBasedSecurityStatus
  } catch { $state.DmaProtectionAvailable = "Unknown: $_" }
  try {
    $nic = @(Get-PnpDevice -PresentOnly | Where-Object HardwareID -contains 'PCI\VEN_8086&DEV_7E40&SUBSYS_40908086&REV_20')
    if ($nic.Count -ne 1) { throw "Expected one adapter, found $($nic.Count)" }
    $property = Get-PnpDeviceProperty -InstanceId $nic[0].InstanceId -KeyName DEVPKEY_Device_DmaRemappingPolicy
    $state.AdapterDmaRemappingPolicy = if ($property.Type -eq 'Empty' -or $null -eq $property.Data) { 'Unreported' } else { $property.Data }
  } catch { $state.AdapterDmaRemappingPolicy = "Unknown: $_" }
  $lines = & bcdedit.exe /enum '{current}' 2>&1
  $state.BcdTestSigning = if ($LASTEXITCODE) { 'Unknown (BCD inaccessible)' }
    elseif ($lines -match '^\s*testsigning\s+') { ($lines -match '^\s*testsigning\s+' | Out-String).Trim() }
    else { 'No explicit value on current loader entry' }
}
[pscustomobject]$state
