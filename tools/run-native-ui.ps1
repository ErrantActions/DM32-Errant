param(
    [string]$Firmware = (Join-Path $PSScriptRoot '..\..\Stock-Firmware\DM32_L01_048_20250821.bin'),
    [string]$WslDistro = 'K2DebianKernelBuilder',
    [string]$EmulatorRoot = '\\wsl.localhost\K2DebianKernelBuilder\root\dm32-errant-emulation',
    [ValidateRange(1,65535)][int]$Port = 8768
)

$ErrorActionPreference = 'Stop'
$base = Split-Path -Parent $PSScriptRoot
$env:DM32_UI_SCRIPT = Join-Path $PSScriptRoot 'stock_ui.py'
$env:DM32_FIRMWARE = (Resolve-Path -LiteralPath $Firmware).Path
$env:DM32_WORKDIR = $EmulatorRoot
$env:DM32_OUT = Join-Path $base "local\native-ui-live-$Port"
$env:DM32_PORT = "$Port"
$env:DM32_NATIVE_BUILD = (Resolve-Path -LiteralPath (Join-Path $base 'local\native-ui')).Path
$env:DM32_DATA = (Resolve-Path -LiteralPath (Join-Path $base 'local\fixtures\synthetic-datachip-v2.bin')).Path
$variables = 'DM32_UI_SCRIPT/p:DM32_FIRMWARE/p:DM32_WORKDIR/p:DM32_OUT/p:DM32_NATIVE_BUILD/p:DM32_DATA/p:DM32_PORT'
$env:WSLENV = if ($env:WSLENV) { "$($env:WSLENV):$variables" } else { $variables }
wsl.exe -d $WslDistro --cd $base -- sh -lc 'exec python3 "$DM32_UI_SCRIPT" --firmware "$DM32_FIRMWARE" --workdir "$DM32_WORKDIR" --out "$DM32_OUT" --data-flash "$DM32_DATA" --native-build "$DM32_NATIVE_BUILD" --port "$DM32_PORT"'
if ($LASTEXITCODE -ne 0) { throw "Native UI exited with code $LASTEXITCODE." }
