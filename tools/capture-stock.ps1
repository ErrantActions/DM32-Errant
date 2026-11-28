param(
    [string[]]$Keys = @(),
    [string]$Url = 'http://127.0.0.1:8765',
    [string]$OutputDirectory = (Join-Path $PSScriptRoot ("..\local\ui-references\" + (Get-Date -Format 'yyyyMMdd-HHmmss')))
)

$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Path $OutputDirectory -Force | Out-Null
$OutputDirectory = (Resolve-Path -LiteralPath $OutputDirectory).Path
$records = [System.Collections.Generic.List[object]]::new()

function Save-Lcd([int]$Step, [string]$Key) {
    $safeKey = $Key -replace '[^a-zA-Z0-9_-]', '_'
    $destination = Join-Path $OutputDirectory ('{0:D2}-{1}.png' -f $Step, $safeKey)
    if (Test-Path -LiteralPath $destination) {
        throw "Refusing to overwrite $destination. Use a new capture directory."
    }
    $candidate = Join-Path $OutputDirectory ([Guid]::NewGuid().ToString() + '.png')
    $lastHash = ''
    $deadline = [DateTime]::UtcNow.AddSeconds(30)
    try {
        do {
            $response = Invoke-WebRequest "$Url/screen.png" -OutFile $candidate -PassThru -SkipHttpErrorCheck -TimeoutSec 5
            if ($response.StatusCode -eq 503) {
                Write-Warning 'LCD repaint in progress; waiting for a complete frame.'
                Start-Sleep -Milliseconds 250
                continue
            }
            if ($response.StatusCode -ne 200) {
                throw "LCD capture failed with HTTP $($response.StatusCode)."
            }
            if (-not ($response.Headers['Content-Type'] -contains 'image/png')) {
                throw 'The capture endpoint did not return a PNG.'
            }
            $bytes = [System.IO.File]::ReadAllBytes($candidate)
            if ($bytes.Length -lt 24 -or [BitConverter]::ToString($bytes, 0, 8) -ne '89-50-4E-47-0D-0A-1A-0A') {
                throw 'The LCD capture has an invalid PNG header.'
            }
            if ([BitConverter]::ToString($bytes, 16, 8) -ne '00-00-02-D0-00-00-03-C0') {
                throw 'Expected a 720x960 PNG (the 240x320 LCD at 3x scale).'
            }
            $hash = (Get-FileHash -LiteralPath $candidate -Algorithm SHA256).Hash
            if ($hash -eq $lastHash) {
                Move-Item -LiteralPath $candidate -Destination $destination
                $records.Add([pscustomobject]@{
                    step = $Step
                    key = $Key
                    file = (Split-Path -Leaf $destination)
                    captured_utc = [DateTime]::UtcNow.ToString('o')
                })
                Write-Output "Captured $destination"
                return
            }
            $lastHash = $hash
            Start-Sleep -Seconds 1
        } while ([DateTime]::UtcNow -lt $deadline)
        throw "LCD did not settle after $Key; no reference capture was accepted."
    } finally {
        if (Test-Path -LiteralPath $candidate) {
            Remove-Item -LiteralPath $candidate
        }
    }
}

Save-Lcd 0 'Start'
for ($index = 0; $index -lt $Keys.Count; $index++) {
    $key = $Keys[$index]
    $status = Invoke-RestMethod "$Url/status" -TimeoutSec 5
    if (-not $status.running -or $status.pending_key_reads -ne 0) {
        throw "Guest is not ready for $key."
    }
    Invoke-RestMethod "$Url/key" -Method Post -ContentType 'application/json' -Body (@{ key = $key } | ConvertTo-Json -Compress) -TimeoutSec 5 | Out-Null
    $deadline = [DateTime]::UtcNow.AddSeconds(30)
    do {
        Start-Sleep -Milliseconds 250
        $status = Invoke-RestMethod "$Url/status" -TimeoutSec 5
        if ([DateTime]::UtcNow -gt $deadline) {
            throw "Key $key did not finish within 30 seconds."
        }
    } while ($status.pending_key_reads -ne 0)
    Save-Lcd ($index + 1) $key
}
ConvertTo-Json -InputObject @($records.ToArray()) -Depth 3 | Set-Content -LiteralPath (Join-Path $OutputDirectory 'captures.json') -Encoding utf8
