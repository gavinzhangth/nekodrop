# Builds, stages and signs the register-proxy driver package. Needs no
# elevation and changes no trust settings: the signing certificate only lands
# in the personal store, non-exportable. From winawdl's package-driver.ps1.
[CmdletBinding(DefaultParameterSetName='Proxy')]
param(
  [Parameter(Mandatory,ParameterSetName='Probe')][switch]$MeteorLakeProbe,
  [Parameter(Mandatory,ParameterSetName='Radio')][switch]$MeteorLakeRadio,
  [Parameter(ParameterSetName='Probe')][Parameter(ParameterSetName='Radio')]
  [ValidatePattern('^[a-fA-F0-9]{40}$')][string]$SignerThumbprint
)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\toolchain.ps1"
. "$PSScriptRoot\driver-settings.ps1"

$buildArgs = @{}
if ($MeteorLakeProbe) { $buildArgs.MeteorLakeProbe = $true }
if ($MeteorLakeRadio) { $buildArgs.MeteorLakeRadio = $true }
& "$repoRoot\driver\regproxy\build.ps1" @buildArgs | Out-Null
$tools = Initialize-Toolchain

if ($MeteorLakeProbe -or $MeteorLakeRadio) {
  if ($MeteorLakeRadio) {
    $build = "$repoRoot\build\mtl-umdf-radio"
    $infName = 'nekodrop-mtl-radio'
    $dllName = 'winawdl_regproxy.dll'
    $subject = 'CN=nekodrop Meteor Lake radio (local)'
  } else {
    $build = "$repoRoot\build\mtl-umdf-probe"
    $infName = 'nekodrop-mtl-umdf'
    $dllName = "$infName.dll"
    $subject = 'CN=nekodrop Meteor Lake identification (local)'
  }
  $package = Join-Path $build ('signed-' + [guid]::NewGuid())
  New-Item -ItemType Directory $package | Out-Null
  $files = "$infName.cat", $dllName, "$infName.inf"
  foreach ($file in $files) { Copy-Item -LiteralPath "$build\package\$file" $package }
  $publicName = "$infName.cer"
} else {
  $package = $DriverSettings.PackageDir
  if (Test-Path $package) { Remove-Item $package -Recurse -Force }
  New-Item -ItemType Directory -Force $package | Out-Null
  foreach ($file in $DriverSettings.PackageFiles) {
    Copy-Item (Join-Path $DriverSettings.BuildDir $file) $package
  }
  $subject = $DriverSettings.CertSubject
  $publicName = $DriverSettings.CertFile
  $now = Get-Date
  $version = "0.1.$(($now - [datetime]'2026-01-01').Days).$($now.Hour * 60 + $now.Minute)"
  & $tools.StampInf -f (Join-Path $package $DriverSettings.InfName) -d * -v $version | Out-Null
  if ($LASTEXITCODE -ne 0) { throw "stampinf failed ($LASTEXITCODE)" }
  & $tools.Inf2Cat "/driver:$package" /os:10_X64 /uselocaltime
  if ($LASTEXITCODE -ne 0) { throw "Inf2Cat failed ($LASTEXITCODE)" }
}

$cert = $null
if ($SignerThumbprint) {
  $cert = Get-Item -LiteralPath "Cert:\CurrentUser\My\$SignerThumbprint"
  if (!$cert.HasPrivateKey) { throw 'Selected signer has no private key' }
} elseif ($PSCmdlet.ParameterSetName -eq 'Proxy') {
  $cert = Get-ChildItem Cert:\CurrentUser\My |
          Where-Object { $_.Subject -eq $subject -and $_.HasPrivateKey } |
          Sort-Object NotAfter | Select-Object -Last 1
}
$oneUseSigner = ($MeteorLakeProbe -or $MeteorLakeRadio) -and !$cert
if (-not $cert) {
  $cert = New-SelfSignedCertificate -Type CodeSigningCert `
            -Subject $subject `
            -CertStoreLocation Cert:\CurrentUser\My `
            -KeyExportPolicy NonExportable -HashAlgorithm SHA256 `
            -NotAfter (Get-Date).AddYears(2)
}

try {
  $signed = Get-ChildItem $package -Include *.cat, *.dll -Recurse
  & $tools.SignTool sign /fd SHA256 /sha1 $cert.Thumbprint /s My @($signed.FullName)
  if ($LASTEXITCODE -ne 0) { throw "signtool failed ($LASTEXITCODE)" }
  Export-Certificate -Cert $cert -FilePath (Join-Path $package $publicName) | Out-Null
  "Package ready in $package"
  "Signed with $($cert.Subject), thumbprint $($cert.Thumbprint)"
} finally {
  if ($oneUseSigner) { Remove-Item -LiteralPath "Cert:\CurrentUser\My\$($cert.Thumbprint)" -DeleteKey }
}
