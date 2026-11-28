param(
    [string]$WslDistro = 'K2DebianKernelBuilder',
    [string]$EmulatorRoot = '\\wsl.localhost\K2DebianKernelBuilder\root\dm32-errant-emulation'
)

$ErrorActionPreference = 'Stop'
if (-not (Test-Path -LiteralPath $EmulatorRoot)) {
    New-Item -ItemType Directory -Path $EmulatorRoot | Out-Null
}

function Invoke-Linux {
    param([string[]]$Arguments)
    wsl.exe -d $WslDistro --cd $EmulatorRoot -- @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "Emulator build command failed: $($Arguments -join ' ')"
    }
}

$repositories = @(
    @('dm32uv-qemu', 'https://github.com/awkaplan/dm32uv-qemu.git', '6c1cbe1e497a2ce3fc5e1de5f9af5c4a17df4626'),
    @('qemu', 'https://gitlab.com/qemu-project/qemu.git', '022aa313628fd74154d21de13d7bd66db46c044e'),
    @('csky-qemu', 'https://github.com/awkaplan/csky-qemu.git', '74ec08fbc9f894fc43e766cdafc0d3483dbe54e5')
)
foreach ($repository in $repositories) {
    $name, $url, $revision = $repository
    if (Test-Path -LiteralPath (Join-Path $EmulatorRoot "$name\.git")) {
        $head = wsl.exe -d $WslDistro --cd $EmulatorRoot -- git -C $name rev-parse HEAD
        if ($LASTEXITCODE -ne 0 -or $head -ne $revision) {
            throw "$name is not at the required revision. Use a separate build directory; existing sources were not changed."
        }
    } else {
        Invoke-Linux -Arguments @('git', 'init', $name)
        Invoke-Linux -Arguments @('git', '-C', $name, 'fetch', '--depth', '1', $url, $revision)
        Invoke-Linux -Arguments @('git', '-C', $name, 'checkout', '--detach', 'FETCH_HEAD')
    }
}
Invoke-Linux -Arguments @('bash', 'csky-qemu/install.sh', 'qemu')
Invoke-Linux -Arguments @('bash', 'dm32uv-qemu/install.sh', 'qemu')
Invoke-Linux -Arguments @('sh', '-lc', 'cd qemu && ./configure --target-list=cskyv2-softmmu --disable-docs --enable-vnc && ninja -C build -j 4 qemu-system-cskyv2')
