param(
    [string]$Firmware = (Join-Path $PSScriptRoot '..\..\Stock-Firmware\DM32_L01_048_20250821.bin'),
    [string]$WslDistro = 'K2DebianKernelBuilder',
    [string]$CompilerBin = '\\wsl.localhost\K2DebianKernelBuilder\root\dm32-errant-build\opt\csky-elf\bin'
)

$ErrorActionPreference = 'Stop'
$base = Split-Path -Parent $PSScriptRoot
$env:DM32_NATIVE_BUILDER = Join-Path $PSScriptRoot 'native_ui.py'
$env:DM32_FIRMWARE = (Resolve-Path -LiteralPath $Firmware).Path
$env:CSKY_GCC_DIR = (Resolve-Path -LiteralPath $CompilerBin).ProviderPath
$variables = 'DM32_NATIVE_BUILDER/p:DM32_FIRMWARE/p:CSKY_GCC_DIR/p'
$env:WSLENV = if ($env:WSLENV) { "$($env:WSLENV):$variables" } else { $variables }
wsl.exe -d $WslDistro --cd $base -- sh -lc 'exec python3 "$DM32_NATIVE_BUILDER" --firmware "$DM32_FIRMWARE"'
if ($LASTEXITCODE -ne 0) { throw "Native UI build exited with code $LASTEXITCODE." }
