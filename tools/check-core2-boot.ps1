param([string]$Port = 'COM8', [int]$Seconds = 15)
$ErrorActionPreference = 'Stop'
$serial = New-Object System.IO.Ports.SerialPort $Port,115200,'None',8,'One'
$serial.DtrEnable = $false
$serial.RtsEnable = $false
$serial.Encoding = [Text.Encoding]::UTF8
$capture = [Text.StringBuilder]::new()
try {
    $serial.Open()
    $serial.DiscardInBuffer()
    $serial.RtsEnable = $true
    Start-Sleep -Milliseconds 100
    $serial.RtsEnable = $false
    $timer = [Diagnostics.Stopwatch]::StartNew()
    while ($timer.Elapsed.TotalSeconds -lt $Seconds) {
        [void]$capture.Append($serial.ReadExisting())
        Start-Sleep -Milliseconds 100
    }
} finally {
    if ($serial.IsOpen) { $serial.Close() }
    $serial.Dispose()
}
$output = $capture.ToString()
Write-Output $output
if ($output -match 'Guru Meditation|panic.ed|Brownout|abort\(\)') {
    throw 'FAIL: hardware boot crashed.'
}
$versionHeader = Get-Content -Raw -LiteralPath (Join-Path $PSScriptRoot '../version.h')
if ($versionHeader -notmatch '#define\s+PIG_TING_VERSION\s+"([^"]+)"') { throw 'Missing firmware version.' }
$startupPattern = '\u5c0f\u732a\u5a77 v' + [regex]::Escape($Matches[1]) + ' \u542f\u52a8!'
if ($output -notmatch $startupPattern -or $output -notmatch '\u7b49\u7ea7:') {
    throw 'FAIL: application startup confirmation was not received.'
}
if ([regex]::Matches($output, $startupPattern).Count -ne 1) {
    throw 'FAIL: unexpected repeated application startup.'
}
Write-Output "PASS: startup confirmed; no crash during $Seconds seconds."
