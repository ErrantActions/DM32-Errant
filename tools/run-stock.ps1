param(
    [string]$Firmware = (Join-Path $PSScriptRoot '..\..\Stock-Firmware\DM32_L01_048_20250821.bin'),
    [string]$DataFlash = '',
    [string]$WslDistro = 'K2DebianKernelBuilder',
    [string]$EmulatorRoot = '\\wsl.localhost\K2DebianKernelBuilder\root\dm32-errant-emulation'
)

$ErrorActionPreference = 'Stop'
$base = Split-Path -Parent $PSScriptRoot
$env:DM32_UI_SCRIPT = Join-Path $PSScriptRoot 'stock_ui.py'
$env:DM32_FIRMWARE = (Resolve-Path -LiteralPath $Firmware).Path
$env:DM32_WORKDIR = $EmulatorRoot
$env:DM32_OUT = Join-Path $base 'local\stock-ui'
$env:DM32_DATA = if ($DataFlash) { (Resolve-Path -LiteralPath $DataFlash).Path } else { '' }
$variables = 'DM32_UI_SCRIPT/p:DM32_FIRMWARE/p:DM32_WORKDIR/p:DM32_OUT/p:DM32_DATA/p'
$env:WSLENV = if ($env:WSLENV) { "$($env:WSLENV):$variables" } else { $variables }
wsl.exe -d $WslDistro --cd $base -- sh -lc 'exec python3 "$DM32_UI_SCRIPT" --firmware "$DM32_FIRMWARE" --workdir "$DM32_WORKDIR" --out "$DM32_OUT" --data-flash "$DM32_DATA"'
if ($LASTEXITCODE -ne 0) {
    throw "Stock UI exited with code $LASTEXITCODE."
}
