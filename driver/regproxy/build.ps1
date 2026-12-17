# Compiles the normal proxy, its fixed-read probe, or a private Dell radio package.
# Signing and installation are separate, deliberate steps.
[CmdletBinding(DefaultParameterSetName='Release')]
param(
  [Parameter(Mandatory,ParameterSetName='Probe')][switch]$MeteorLakeProbe,
  [Parameter(Mandatory,ParameterSetName='Radio')][switch]$MeteorLakeRadio
)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\..\..\scripts\toolchain.ps1"

# 2.31: the newest UMDF Windows 10 2004-22H2 has (2.33 is Windows 11 only, issue #3).
$umdfVersion = '2.31'
$tools = Initialize-Toolchain -UmdfVersion $umdfVersion
$umdfMajor, $umdfMinor = $umdfVersion.Split('.')
$out = Join-Path $PSScriptRoot 'build'
$name = 'winawdl_regproxy'
$sources = @("$PSScriptRoot\regproxy.c")
$pkg = $out
$infName = $name
if ($MeteorLakeProbe) {
  $name = 'nekodrop-mtl-umdf'
  $infName = $name
  $out = Join-Path $PSScriptRoot '..\..\build\mtl-umdf-probe'
  $pkg = Join-Path $out 'package'
  $sources = @('/DNEKO_MTL_PROBE_ONLY') + $sources + "$PSScriptRoot\mtl_probe.cpp"
} elseif ($MeteorLakeRadio) {
  $infName = 'nekodrop-mtl-radio'
  $out = Join-Path $PSScriptRoot '..\..\build\mtl-umdf-radio'
  $pkg = Join-Path $out 'package'
}
New-Item -ItemType Directory -Force $pkg | Out-Null

Push-Location $out
try {
  # C4324 fires inside the kit's own wdfrequest.h.
  & $tools.Cl /nologo /W4 /WX /wd4324 /O2 /GS /guard:cf /Zi /MT `
      /DUNICODE /D_UNICODE /D_AMD64_ /D_WIN64 `
      "/DUMDF_VERSION_MAJOR=$umdfMajor" "/DUMDF_VERSION_MINOR=$umdfMinor" `
      "/Fd$out\$name.pdb" @sources `
      /link /DLL "/OUT:$out\$name.dll" /SUBSYSTEM:WINDOWS /GUARD:CF /DEBUG /INCREMENTAL:NO /OPT:REF /OPT:ICF `
      '/PDBALTPATH:%_PDB%' `
      WdfDriverStubUm.lib ntdll.lib mincore.lib
  if ($LASTEXITCODE -ne 0) { throw "regproxy.c failed to compile ($LASTEXITCODE)" }
} finally { Pop-Location }

if ($MeteorLakeRadio) {
  # Reuse the production DLL, ACL, UMDF settings and WUDFRd registration.
  # Keep the exact-match model and catalog out of the release package.
  $inf = Get-Content -Raw -LiteralPath "$PSScriptRoot\$name.inf"
  $header = [regex]'\A(?:;[^\r\n]*\r?\n|\r?\n)+(?=\[Version\])'
  $models = [regex]'(?ms)(^\[Models\.NTamd64\.10\.0\.\.\.19041\]\r?\n).*?(?=^\[)'
  $catalog = [regex]'(?m)^CatalogFile[ \t]*=[ \t]*winawdl_regproxy\.cat(?=\r?$)'
  if (!$header.IsMatch($inf) -or $models.Matches($inf).Count -ne 1 -or $catalog.Matches($inf).Count -ne 1) {
    throw 'Production proxy INF layout changed. Review the Meteor Lake model and catalog.'
  }
  $inf = $header.Replace($inf, "; SPDX-License-Identifier: MIT`r`n; Experimental exact-match Dell AX211 UMDF radio proxy.`r`n`r`n")
  $inf = $models.Replace($inf, '${1}%DeviceDesc% = RegProxy, PCI\VEN_8086&DEV_7E40&SUBSYS_40908086&REV_20' + "`r`n`r`n")
  $inf = $catalog.Replace($inf, "CatalogFile = $infName.cat")
  [IO.File]::WriteAllText("$pkg\$infName.inf", $inf, [Text.Encoding]::ASCII)
} else {
  Copy-Item "$PSScriptRoot\$name.inf" $pkg -Force
}
# Basic validation (/v), not the Windows Driver rules (/w): those require the
# reflector through Include/Needs WUDFRD.inf, which leaves the device without a
# function driver on Windows 10 (#18). The package is signed on the user's PC,
# never submitted for WHQL.
$infMode = if ($MeteorLakeProbe) { '/w' } else { '/v' }
& $tools.InfVerif $infMode "$pkg\$infName.inf"
if ($LASTEXITCODE -ne 0) { throw "INF validation failed ($LASTEXITCODE)" }

if ($MeteorLakeProbe -or $MeteorLakeRadio) {
  Copy-Item "$out\$name.dll" $pkg -Force
  & $tools.Inf2Cat "/driver:$pkg" /os:10_CO_X64 /uselocaltime
  if ($LASTEXITCODE -ne 0) { throw "Inf2Cat failed ($LASTEXITCODE)" }
}
Get-ChildItem $pkg -Include *.dll, *.inf, *.cat -Recurse | Select-Object Name, Length
