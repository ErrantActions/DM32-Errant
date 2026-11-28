param(
    [string]$Firmware = (Join-Path $PSScriptRoot '..\..\Stock-Firmware\DM32_L01_048_20250821.bin'),
    [string]$WslDistro = 'K2DebianKernelBuilder',
    [string]$EmulatorRoot = '\\wsl.localhost\K2DebianKernelBuilder\root\dm32-errant-emulation'
)

$ErrorActionPreference = 'Stop'
$base = Split-Path -Parent $PSScriptRoot
$env:DM32_UI_VERIFY = Join-Path $PSScriptRoot 'verify_native_ui.py'
$env:DM32_FIRMWARE = (Resolve-Path -LiteralPath $Firmware).ProviderPath
$env:DM32_WORKDIR = $EmulatorRoot
$variables = 'DM32_UI_VERIFY/p:DM32_FIRMWARE/p:DM32_WORKDIR/p'
$env:WSLENV = if ($env:WSLENV) { "$($env:WSLENV):$variables" } else { $variables }
wsl.exe -d $WslDistro --cd $base -- sh -lc 'exec python3 "$DM32_UI_VERIFY" --firmware "$DM32_FIRMWARE" --workdir "$DM32_WORKDIR"'
if ($LASTEXITCODE -ne 0) { throw "Native UI verification exited with code $LASTEXITCODE." }
