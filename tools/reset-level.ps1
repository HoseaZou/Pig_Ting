param([string]$Port = 'COM8')
# Requires the maintenance sketch in tools/reset-level to be flashed first.
# It refuses to send a command unless that sketch announces itself.
$ErrorActionPreference = 'Stop'
$serial = New-Object System.IO.Ports.SerialPort $Port,115200,'None',8,'One'
$serial.DtrEnable = $false
$serial.RtsEnable = $false
$capture = [Text.StringBuilder]::new()
$sent = $false
try {
    $serial.Open()
    $serial.DiscardInBuffer()
    $serial.RtsEnable = $true
    Start-Sleep -Milliseconds 100
    $serial.RtsEnable = $false
    $timer = [Diagnostics.Stopwatch]::StartNew()
    while ($timer.Elapsed.TotalSeconds -lt 20) {
        [void]$capture.Append($serial.ReadExisting())
        $output = $capture.ToString()
        if (!$sent -and $output.Contains('RESET_TOOL_READY:')) {
            $serial.Write("RESET_LEVEL`n")
            $sent = $true
        }
        if ($output.Contains('RESET_FAIL:') -or
            $output.Contains('RESET_OK no study, wardrobe, achievements or settings keys written')) { break }
        Start-Sleep -Milliseconds 100
    }
} finally {
    if ($serial.IsOpen) { $serial.Close() }
    $serial.Dispose()
}
$output = $capture.ToString()
Write-Output $output
if (!$sent -or $output.Contains('RESET_FAIL:') -or
    !$output.Contains('RESET_OK level=1 exp=0; all other pet bytes preserved') -or
    !$output.Contains('RESET_OK no study, wardrobe, achievements or settings keys written')) {
    throw 'Level reset was not verified. Keep the backup; do not erase NVS.'
}
Write-Output 'PASS: reset verified. Flash the normal game back now.'
