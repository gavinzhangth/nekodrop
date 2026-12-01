# Read-only by default. The separate capture switch is for an approved local
# console session with a trusted diagnostic package and Intel backup.
[CmdletBinding(DefaultParameterSetName='Inventory')]
param(
  [Parameter(Mandatory,ParameterSetName='Capture')][switch]$CaptureAndRestore,
  [Parameter(Mandatory,ParameterSetName='Alive')][switch]$FirmwareAliveAndRestore,
  [Parameter(Mandatory,ParameterSetName='Check')][switch]$CheckFirmwareAlivePackage,
  [Parameter(Mandatory,ParameterSetName='Alive')][Parameter(Mandatory,ParameterSetName='Capture')][string]$IntelBackupInf,
  [Parameter(ParameterSetName='Check')][Parameter(ParameterSetName='Alive')][Parameter(ParameterSetName='Capture')][string]$ProbePackage,
  [Parameter(ParameterSetName='Capture')][ValidateSet('UMDF','KMDF')][string]$Transport,
  [Parameter(Mandatory,ParameterSetName='Test')][switch]$SelfTest
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
$hardware = 'PCI\VEN_8086&DEV_7E40&SUBSYS_40908086&REV_20'
$enumPath = 'HKLM:\SYSTEM\CurrentControlSet\Enum'
$umdfRecordKey = '{218b4f26-2d50-4dca-ab6c-e47faa77a604} 2'

function Get-ProbePackageInfo([string]$kind) {
  if ($kind -eq 'ALIVE') {
    return @{ Name='nekodrop-mtl-alive'; Source='kdriver\alive'; Build='build\kdriver-alive\package'
      Binary='sys'; Policy='/kp'; Service='nekodrop-mtl-alive' }
  }
  if ($kind -eq 'UMDF') {
    return @{ Name='nekodrop-mtl-umdf'; Source='driver\regproxy'; Build='build\mtl-umdf-probe\package'
      Binary='dll'; Policy='/pa'; Service='WUDFRd' }
  }
  return @{ Name='nekodrop-mtl-probe'; Source='kdriver\probe'; Build='build\kdriver-probe\package'
    Binary='sys'; Policy='/kp'; Service='nekodrop-mtl-probe' }
}

# Older capture commands supplied just the signed KMDF package directory.
function Get-CaptureTransport([string]$requested, [string]$package) {
  if ($requested) { return $requested }
  if (!$package) { return 'UMDF' }
  $kinds = @('UMDF','KMDF' | Where-Object {
    $info = Get-ProbePackageInfo $_
    Test-Path -LiteralPath (Join-Path $package ($info.Name + '.inf')) -PathType Leaf
  })
  if ($kinds.Count -ne 1) { throw 'Expected a single diagnostic INF in the supplied package directory' }
  return $kinds[0]
}

function Get-OnlyPresentInstance([object[]]$devices = @(Get-PnpDevice -PresentOnly)) {
  # PnP already returns the complete HardwareID multi-string for each present
  # device. Match the same ID across all devices as UpdateDriverForPlugAndPlayDevices.
  $matchesHere = @($devices | Where-Object { $_.HardwareID -contains $hardware })
  if ($matchesHere.Count -ne 1) { throw "Expected one present device matching $hardware, found $($matchesHere.Count)" }
  $matchesHere[0]
}
function Invoke-CaptureTransaction($bind, $read, $restore) {
  try {
    & $bind
    & $read
  } finally {
    & $restore
  }
}
function Test-FreshReport([string]$text, [long]$start) {
  $header = '^v=1 time=(\d+) pci=8086:7e40 subsys=40908086 pciRev=20 CSR_HW_REV=0x[0-9a-f]{8} CSR_HW_RF_ID=0x[0-9a-f]{8} '
  $fields = 'mac=[0-9a-f]+ macStep=[0-9a-f] rf=[0-9a-f]+ rfStep=[0-9a-f] dash=[0-9a-f] flavor=[0-9a-f] cdb=[01] jacket=[01] source=csr '
  if ($text -notmatch ($header + $fields + 'status=[a-z-]+ prefix=[a-z0-9-]* offlineApi=\d+$')) { return $false }
  [long]$time = 0
  return [long]::TryParse($Matches[1], [ref]$time) -and $time -ge $start -and $time -le [DateTime]::UtcNow.ToFileTimeUtc()
}
function Test-AliveReceipt([string]$text) {
  $prefix = '^v=1 rev=00000441 rf=2010d000 ok=1 hwTouched=1 masterStopped=1 dmaPages=[1-9]\d* '
  if ($text -notmatch ($prefix + 'aliveVer=6 len=144 status=cafe sku=([a-f0-9]{8}/[a-f0-9]{8}/[a-f0-9]{8}) raw=([a-f0-9]{288}) detail=ok$')) { return $false }
  $sku = $Matches[1]
  $hex = $Matches[2]
  $bytes = [byte[]]::new(144)
  for ($i = 0; $i -lt $bytes.Length; $i++) { $bytes[$i] = [Convert]::ToByte($hex.Substring(2*$i,2),16) }
  $rawSku = (116,120,124 | ForEach-Object { '{0:x8}' -f [BitConverter]::ToUInt32($bytes,$_) }) -join '/'
  return [BitConverter]::ToUInt16($bytes,0) -eq 0xcafe -and $rawSku -eq $sku -and $sku -ne '00000000/00000000/00000000'
}
function Initialize-AliveClient {
  if ('MtlFirmwareAlive' -as [type]) { return }
  Add-Type -TypeDefinition @'
using System;
using System.ComponentModel;
using System.Runtime.InteropServices;
using System.Text;
using Microsoft.Win32.SafeHandles;
public static class MtlFirmwareAlive {
  [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
  static extern SafeFileHandle CreateFile(string path, uint access, uint share, IntPtr sa, uint disposition, uint flags, IntPtr template);
  [DllImport("kernel32.dll", SetLastError=true)]
  static extern bool DeviceIoControl(SafeFileHandle device, uint code, IntPtr input, int inputBytes, [Out] byte[] output, int outputBytes, out int returned, IntPtr overlapped);
  public static string Capture() {
    using (var device = CreateFile(@"\\.\Global\NekodropMtlAlive", 0xc0000000, 0, IntPtr.Zero, 3, 0, IntPtr.Zero)) {
      if (device.IsInvalid) throw new Win32Exception(Marshal.GetLastWin32Error());
      byte[] output = new byte[1024];
      int n;
      if (!DeviceIoControl(device, 0x22e000, IntPtr.Zero, 0, output, output.Length, out n, IntPtr.Zero))
        throw new Win32Exception(Marshal.GetLastWin32Error());
      return Encoding.ASCII.GetString(output, 0, n);
    }
  }
}
'@
}
if ($SelfTest) {
  Initialize-AliveClient
  $raw = [byte[]]::new(144)
  $raw[0] = 0xfe; $raw[1] = 0xca; $raw[116] = 1
  $hex = [BitConverter]::ToString($raw).Replace('-','').ToLowerInvariant()
  $alive = "v=1 rev=00000441 rf=2010d000 ok=1 hwTouched=1 masterStopped=1 dmaPages=550 aliveVer=6 len=144 status=cafe sku=00000001/00000000/00000000 raw=$hex detail=ok"
  if (!(Test-AliveReceipt $alive) -or (Test-AliveReceipt ($alive.Replace('masterStopped=1','masterStopped=0'))) -or
      (Test-AliveReceipt ($alive.Replace('sku=00000001','sku=00000002'))) -or (Test-AliveReceipt ($alive.Replace('len=144','len=143')))) {
    throw 'ALIVE receipt validation failed'
  }
  if ((Get-CaptureTransport '' '') -ne 'UMDF') { throw 'Expected UMDF as the capture default' }
  foreach ($kind in 'UMDF','KMDF') {
    $info = Get-ProbePackageInfo $kind
    $src = Join-Path (Join-Path $repo $info.Source) ($info.Name + '.inf')
    if ((Get-CaptureTransport '' (Split-Path $src)) -ne $kind -or
        (Get-CaptureTransport $kind '') -ne $kind) { throw "$kind transport selection mismatch" }
    $inf = Get-Content -Raw -LiteralPath $src
    if (!$inf.Contains($info.Name + '.' + $info.Binary) -or !$inf.Contains($info.Name + '.cat')) {
      throw "$kind diagnostic package metadata mismatch"
    }
    if ($kind -eq 'UMDF' -and (!$inf.Contains($hardware) -or $info.Policy -ne '/pa')) { throw 'UMDF preflight mismatch' }
    if ($kind -eq 'KMDF' -and $info.Policy -ne '/kp') { throw 'KMDF preflight mismatch' }
  }
  $target = [pscustomobject]@{InstanceId='target'; HardwareID=@('another-id',$hardware)}
  $other = [pscustomobject]@{InstanceId='other'; HardwareID=@($hardware.Replace('REV_20','REV_21'))}
  if ((Get-OnlyPresentInstance @($other,$target)).InstanceId -ne 'target') { throw 'hardware ID list match failed' }
  foreach ($count in 0,2) {
    $devices = @($other) + (@($target) * $count)
    $rejected = $false
    try { $null = Get-OnlyPresentInstance $devices } catch {
      if ($_.Exception.Message -notlike "*found $count") { throw }
      $rejected = $true
    }
    if (!$rejected) { throw "Accepted $count matching devices" }
  }
  foreach ($failure in 'none','bind','read','restore') {
    $steps = [Collections.Generic.List[string]]::new()
    $caught = $null
    try {
      Invoke-CaptureTransaction { $steps.Add('bind'); if ($failure -eq 'bind') { throw 'bind' } } {
        $steps.Add('read'); if ($failure -eq 'read') { throw 'read' }
      } { $steps.Add('restore'); if ($failure -eq 'restore') { throw 'restore' } }
    } catch { $caught = $_.Exception.Message }
    $want = if ($failure -eq 'bind') { 'bind,restore' } else { 'bind,read,restore' }
    if (($steps -join ',') -ne $want -or ($failure -ne 'none' -and $caught -ne $failure) -or
        ($failure -eq 'none' -and $caught)) { throw "transaction regression: $failure" }
  }
  $sample = 'v=1 time=42 pci=8086:7e40 subsys=40908086 pciRev=20 CSR_HW_REV=0x00000441 CSR_HW_RF_ID=0x0010d000 mac=44 macStep=1 rf=10d rfStep=0 dash=0 flavor=0 cdb=0 jacket=0 source=csr status=offline-candidate prefix=iwlwifi-ma-b0-gf-a0 offlineApi=89'
  $unknown = $sample.Replace('status=offline-candidate prefix=iwlwifi-ma-b0-gf-a0 offlineApi=89',
                            'status=needs-crf prefix= offlineApi=0').Replace('0010d000','00000000').Replace('rf=10d','rf=0')
  if (!(Test-FreshReport $sample 41) -or !(Test-FreshReport $unknown 41) -or (Test-FreshReport $sample 43) -or
      (Test-FreshReport ($sample.Replace('time=42','time=9223372036854775807')) 41) -or
      (Test-FreshReport ($sample.Replace('7e40','2729')) 41) -or
      (Test-FreshReport ($sample.Replace('source=csr','')) 41)) { throw 'capture identity/freshness regression' }
  'Probe device selection, transaction and report checks passed (simulated)'
  return
}

function Get-Binding([string]$instance) {
  $key = Get-ItemProperty -LiteralPath "$enumPath\$instance"
  $class = Get-ItemProperty -LiteralPath "HKLM:\SYSTEM\CurrentControlSet\Control\Class\$($key.Driver)"
  [pscustomobject]@{ InstanceId=$instance; Provider=$class.ProviderName; Version=$class.DriverVersion
    Inf=$class.InfPath; Section=$class.InfSection; Service=$key.Service }
}
function Get-ProbeRecord([string]$instance, [string]$kind) {
  if ($kind -eq 'UMDF') {
    $prop = Get-PnpDeviceProperty -InstanceId $instance -KeyName $umdfRecordKey -ErrorAction SilentlyContinue
    if ($prop.Type -eq 'String') { return $prop.Data }
    return
  }
  $parameters = Get-Item -LiteralPath "$enumPath\$instance\Device Parameters" -ErrorAction SilentlyContinue
  if ($parameters) { $parameters.GetValue('NekodropMtlProbeV1', $null) }
}
if (!$CaptureAndRestore -and !$FirmwareAliveAndRestore -and !$CheckFirmwareAlivePackage) {
  foreach ($model in (Get-ChildItem -LiteralPath "$enumPath\PCI" | Where-Object PSChildName -match '^VEN_8086&DEV_(7E40|2729)&')) {
    foreach ($key in (Get-ChildItem -LiteralPath $model.PSPath)) {
      $id = "PCI\$($model.PSChildName)\$($key.PSChildName)"
      Get-Binding $id
      Get-ProbeRecord $id 'UMDF'
      Get-ProbeRecord $id 'KMDF'
    }
  }
  return
}

function Get-PublishedProbe {
  # Compare exact package bytes. Never delete a package based on its name or provider alone.
  foreach ($inf in (Get-ChildItem "$env:windir\INF" -Filter 'oem*.inf' -File | Where-Object Length -eq $probeLength)) {
    if ((Get-FileHash -LiteralPath $inf.FullName).Hash -eq $probeHash) { $inf.Name }
  }
}
function Set-Binding([string]$inf) {
  if ((Get-OnlyPresentInstance).InstanceId -ne $id) { throw 'Present device identity changed' }
  $reboot = $false
  if (![MtlProbeSetup]::UpdateDriverForPlugAndPlayDevices([IntPtr]::Zero, $hardware, $inf, 5, [ref]$reboot)) {
    throw [ComponentModel.Win32Exception]::new([Runtime.InteropServices.Marshal]::GetLastWin32Error())
  }
  if ($reboot) { throw 'PnP reports a required reboot. Follow MTL-RECOVERY.md at the local console.' }
}
function Test-OriginalBinding {
  try {
    $now = Get-Binding $id
    return ($now.Inf -eq $baseline.Inf -and $now.Provider -eq $baseline.Provider -and $now.Version -eq $baseline.Version -and
      $now.Service -eq $baseline.Service -and (Get-PnpDevice -InstanceId $id).Status -eq 'OK')
  } catch { return $false }
}
function Test-IntelInternet($instance) {
  $nic = Get-NetAdapter -Physical -ErrorAction Stop | Where-Object PnPDeviceID -eq $instance
  if (!$nic -or $nic.Status -ne 'Up') { return $false }
  $ip = Get-NetIPAddress -AddressFamily IPv4 -InterfaceIndex $nic.ifIndex -ErrorAction SilentlyContinue |
    Where-Object { $_.AddressState -eq 'Preferred' -and !$_.SkipAsSource } | Select-Object -First 1
  if (!$ip) { return $false }
  if (!(Resolve-DnsName github.com -Type A -DnsOnly -QuickTimeout -ErrorAction SilentlyContinue)) { return $false }
  & curl.exe --noproxy '*' --interface $ip.IPAddress --ipv4 --head --silent --fail --output NUL --max-time 6 'https://github.com/'
  return $LASTEXITCODE -eq 0
}
function Confirm-PackageMember($catalog, $file, $policy) {
  & $toolset.SignTool verify /q $policy /c $catalog $file
  if ($LASTEXITCODE) { throw "Catalog verification ($policy) failed for $file" }
}

function Confirm-AliveImage($pkg,$catalog) {
  $image = Join-Path $pkg 'iwlwifi-ma-b0-gf-a0-89.ucode'
  if ((Get-FileHash -LiteralPath $image).Hash -ne 'FD745741F4B9D722CFDC313747F04B4375C1E30370B97DE59E2E9712E151822E') { throw 'Unexpected API 89 image' }
  Confirm-PackageMember $catalog $image '/kp'
}

if ($CheckFirmwareAlivePackage) {
  $info = Get-ProbePackageInfo 'ALIVE'
  if (!$ProbePackage) { $ProbePackage = Join-Path $repo $info.Build }
  $infName = $info.Name + '.inf'
  if ((Get-FileHash -LiteralPath (Join-Path $ProbePackage $infName)).Hash -ne
      (Get-FileHash -LiteralPath (Join-Path (Join-Path $repo $info.Source) $infName)).Hash) { throw 'Unexpected diagnostic INF' }
  . "$PSScriptRoot\toolchain.ps1"
  $toolset = Initialize-Toolchain
  $catalog = Join-Path $ProbePackage ($info.Name + '.cat')
  Confirm-PackageMember $catalog (Join-Path $ProbePackage $infName) '/kp'
  Confirm-PackageMember $catalog (Join-Path $ProbePackage ($info.Name + '.sys')) '/kp'
  Confirm-AliveImage $ProbePackage $catalog
  'ALIVE package checks passed (no installation)'
  return
}

if (!([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
    [Security.Principal.WindowsBuiltInRole]::Administrator)) { throw 'Approved capture requires a local elevated console.' }
function Invoke-ApprovedCapture {
$Transport = if ($FirmwareAliveAndRestore) { 'ALIVE' } else { Get-CaptureTransport $Transport $ProbePackage }
$present = Get-OnlyPresentInstance
$id = $present.InstanceId
$baseline = Get-Binding $id
if ($present.Status -ne 'OK' -or $baseline.Provider -notmatch '^Intel' -or
    $baseline.Service -notmatch '^Netwtw' -or $baseline.Inf -notmatch '^oem\d+\.inf$') { throw 'Expected a healthy Intel baseline' }
$original = (Get-Item -LiteralPath $IntelBackupInf).FullName
if ((Get-FileHash -LiteralPath $original).Hash -ne (Get-FileHash -LiteralPath "$env:windir\INF\$($baseline.Inf)").Hash) {
  throw 'Backup INF differs from the active published Intel INF'
}
$info = Get-ProbePackageInfo $Transport
if (!$ProbePackage) { $ProbePackage = Join-Path $repo $info.Build }
$infName = $info.Name + '.inf'
$probeInf = (Get-Item -LiteralPath (Join-Path $ProbePackage $infName)).FullName
$probeHash = (Get-FileHash -LiteralPath $probeInf).Hash
$probeLength = (Get-Item -LiteralPath $probeInf).Length
$sourceInf = Join-Path (Join-Path $repo $info.Source) $infName
if ($probeHash -ne (Get-FileHash -LiteralPath $sourceInf).Hash) { throw 'Unexpected diagnostic INF' }
if (@(Get-PublishedProbe).Count) { throw 'Diagnostic package already staged. Review its ownership before capture.' }
. "$PSScriptRoot\toolchain.ps1"
$toolset = Initialize-Toolchain
$pkg = Split-Path $probeInf
$catalog = Join-Path $pkg ($info.Name + '.cat')
Confirm-PackageMember $catalog $probeInf $info.Policy
Confirm-PackageMember $catalog (Join-Path $pkg ($info.Name + '.' + $info.Binary)) $info.Policy
if ($FirmwareAliveAndRestore) {
  Confirm-AliveImage $pkg $catalog
  Initialize-AliveClient
  if (!(Test-IntelInternet $id)) { throw 'Intel WLAN/DNS/HTTPS baseline failed before binding' }
}
# Export the currently bound package with Windows, independent of the supplied
# backup. Restore from this complete distribution directory.
$session = Join-Path $repo ("build\mtl-recovery\probe-" + [guid]::NewGuid())
New-Item -ItemType Directory -Path $session | Out-Null
& pnputil /export-driver $baseline.Inf $session
if ($LASTEXITCODE) { throw 'Cannot export current Intel package' }
$restoreInf = @(Get-ChildItem $session -Recurse -Filter '*.inf' -File | Where-Object {
  (Get-FileHash -LiteralPath $_.FullName).Hash -eq (Get-FileHash -LiteralPath $original).Hash })
if ($restoreInf.Count -ne 1) { throw 'Export did not produce a unique matching Intel INF' }
$restorePath = $restoreInf[0].FullName
$baseline | ConvertTo-Json | Set-Content -LiteralPath "$session\baseline.json" -Encoding UTF8
if (!('MtlProbeSetup' -as [type])) {
  Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class MtlProbeSetup {
  [DllImport("newdev.dll", CharSet=CharSet.Unicode, SetLastError=true)]
  public static extern bool UpdateDriverForPlugAndPlayDevices(IntPtr parent, string hardwareId,
    string infPath, uint flags, out bool reboot);
}
'@
}
Write-Host "Recovery receipt and original driver: $session"
if (!(Test-OriginalBinding)) { throw 'Intel binding changed during preflight' }
$start = [DateTime]::UtcNow.ToFileTimeUtc()
$capture = Invoke-CaptureTransaction { Set-Binding $probeInf } {
  if ($FirmwareAliveAndRestore) {
    $bound = Get-Binding $id
    if ($bound.Service -ne $info.Service -or $bound.Inf -notin @(Get-PublishedProbe)) {
      throw 'Expected ALIVE diagnostic package before requesting firmware boot'
    }
    $report = [MtlFirmwareAlive]::Capture()
    $report | Set-Content -LiteralPath "$session\alive.txt" -Encoding UTF8
    return $report
  }
  for ($i = 0; $i -lt 30; $i++) {
    $report = Get-ProbeRecord $id $Transport
    if (Test-FreshReport $report $start) {
      $bound = Get-Binding $id
      if ($bound.Service -ne $info.Service -or $bound.Inf -notin @(Get-PublishedProbe)) {
        throw 'Fresh sample found but the expected diagnostic package is not bound'
      }
      $report | Set-Content -LiteralPath "$session\capture.txt" -Encoding UTF8
      return $report
    }
    Start-Sleep -Seconds 1
  }
  throw 'No fresh probe record within 30 seconds'
} {
  # Even a failed update can leave the devnode partially rebound.
  Set-Binding $restorePath
  for ($i = 0; $i -lt 15 -and !(Test-OriginalBinding); $i++) { Start-Sleep -Seconds 1 }
  if (!(Test-OriginalBinding)) { throw "Intel binding not restored. Use $session and MTL-RECOVERY.md." }
  foreach ($published in (Get-PublishedProbe)) {
    & pnputil /delete-driver $published | Out-Host
    if ($LASTEXITCODE) { throw "Intel restored, but could not remove diagnostic package $published" }
  }
  if ($FirmwareAliveAndRestore) {
    $until = [DateTime]::UtcNow.AddSeconds(60)
    do {
      $online = Test-IntelInternet $id
      if ($online) { break }
      Start-Sleep -Seconds 2
    } while ([DateTime]::UtcNow -lt $until)
    [pscustomobject]@{ Binding=(Get-Binding $id); IntelDnsHttps=$online } |
      ConvertTo-Json | Set-Content -LiteralPath "$session\restored.json" -Encoding UTF8
    if (!$online) { throw "Intel is rebound but WLAN/DNS/HTTPS recovery is unconfirmed. See $session and MTL-RECOVERY.md." }
  }
}
Write-Output $capture
if ($FirmwareAliveAndRestore) {
  if (!(Test-AliveReceipt $capture)) { throw "Intel restored. Firmware boot or DMA stop was not confirmed. See $session\alive.txt." }
  return
}
if ($capture -notmatch ' status=offline-candidate ') { throw 'Intel restored. The capture did not select an offline firmware candidate.' }
}
$mutex = [Threading.Mutex]::new($false, 'Global\NekodropMtlProbeCapture')
try {
  try { $owned = $mutex.WaitOne(0) } catch [Threading.AbandonedMutexException] { $owned = $true }
  if (!$owned) { throw 'A probe capture is already running' }
  Invoke-ApprovedCapture
} finally {
  if ($owned) { $mutex.ReleaseMutex() }
  $mutex.Dispose()
}
