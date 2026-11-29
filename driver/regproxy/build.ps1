# Compiles the normal proxy or its fixed-read Meteor Lake diagnostic package.
# Signing and installation are separate, deliberate steps.
param([switch]$MeteorLakeProbe)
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
if ($MeteorLakeProbe) {
  $name = 'nekodrop-mtl-umdf'
  $out = Join-Path $PSScriptRoot '..\..\build\mtl-umdf-probe'
  $pkg = Join-Path $out 'package'
  $sources = @('/DNEKO_MTL_PROBE_ONLY') + $sources + "$PSScriptRoot\mtl_probe.cpp"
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

Copy-Item "$PSScriptRoot\$name.inf" $pkg -Force
# Basic validation (/v), not the Windows Driver rules (/w): those require the
# reflector through Include/Needs WUDFRD.inf, which leaves the device without a
# function driver on Windows 10 (#18). The package is signed on the user's PC,
# never submitted for WHQL.
$infMode = if ($MeteorLakeProbe) { '/w' } else { '/v' }
& $tools.InfVerif $infMode "$pkg\$name.inf"
if ($LASTEXITCODE -ne 0) { throw "INF validation failed ($LASTEXITCODE)" }

if ($MeteorLakeProbe) {
  Copy-Item "$out\$name.dll" $pkg -Force
  & $tools.Inf2Cat "/driver:$pkg" /os:10_CO_X64 /uselocaltime
  if ($LASTEXITCODE -ne 0) { throw "Inf2Cat failed ($LASTEXITCODE)" }
}
Get-ChildItem $pkg -Include *.dll, *.inf, *.cat -Recurse | Select-Object Name, Length
