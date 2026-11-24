# Pinned linux-firmware fixtures for the optional Intel MA offline tests.
# Keep these outside the installer's firmware staging directory.
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
$dir = Join-Path $repo 'third_party\linux-firmware-mtl'
$commit = 'a1ebb5ad7eae3caca60b8b3db5792cf43339ba58'
$files = [ordered]@{
  'LICENSES/LICENCE.iwlwifi_firmware' = '16D5040C7CF851FC693B7542E20870935B99802533EA1BFD231C377A2305E5C5'
  'intel/iwlwifi/iwlwifi-ma-b0-gf-a0-83.ucode' = '9386A8294457F527C6E0FA1EAC440C50CBEE801707FDB480A10889770C0D297B'
  'intel/iwlwifi/iwlwifi-ma-b0-gf-a0-89.ucode' = 'FD745741F4B9D722CFDC313747F04B4375C1E30370B97DE59E2E9712E151822E'
  'intel/iwlwifi/iwlwifi-ma-b0-gf-a0.pnvm' = '9D540DDE17B8FCE6BC08D39AC7745BAFA724B6D49825C745AEB5650223424D98'
}
New-Item -ItemType Directory -Force $dir | Out-Null
foreach ($path in $files.Keys) {
  $dest = Join-Path $dir (Split-Path $path -Leaf)
  if (Test-Path -LiteralPath $dest) {
    if ((Get-FileHash -LiteralPath $dest).Hash -ne $files[$path]) { throw "SHA-256 mismatch: $dest" }
    continue
  }
  $temp = "$dest.$([guid]::NewGuid()).part"
  try {
    $url = 'https://gitlab.com/api/v4/projects/kernel-firmware%2Flinux-firmware/repository/files/' +
           [uri]::EscapeDataString($path) + '/raw?ref=' + $commit
    & curl.exe --fail --silent --show-error --location --retry 2 --max-time 120 $url --output $temp
    if ($LASTEXITCODE -ne 0) { throw "download failed: $path" }
    if ((Get-FileHash -LiteralPath $temp).Hash -ne $files[$path]) { throw "SHA-256 mismatch: $path" }
    [IO.File]::Move($temp, $dest)
  } finally {
    if (Test-Path -LiteralPath $temp) { Remove-Item -LiteralPath $temp }
  }
}
"MA firmware fixtures verified at $dir"
