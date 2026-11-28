param(
    [int]$Port = 8766
)

$ErrorActionPreference = 'Stop'
$directory = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\prototype')).Path
Write-Host "Modern radio prototype: http://127.0.0.1:$Port"
Write-Host 'UI simulation only. Stock firmware and QEMU are not modified.'
python -m http.server $Port --bind 127.0.0.1 --directory $directory
if ($LASTEXITCODE -ne 0) {
    throw "Prototype server exited with code $LASTEXITCODE."
}
