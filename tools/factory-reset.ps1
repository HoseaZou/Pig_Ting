param([string]$Port = 'COM8')
# Requires explicit user authorization and the temporary factory-reset sketch.
# Back up NVS first. This script does not flash firmware or erase other namespaces.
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
        if (!$sent -and $output.Contains('FACTORY_RESET_READY:')) {
            $serial.Write("RESET_ALL_PIG_TING`n")
            $sent = $true
        }
        if ($output.Contains('FACTORY_RESET_FAIL') -or
            $output.Contains('FACTORY_RESET_OK namespace=pig_ting remaining_entries=0')) { break }
        Start-Sleep -Milliseconds 100
    }
} finally {
    if ($serial.IsOpen) { $serial.Close() }
    $serial.Dispose()
}
$output = $capture.ToString()
Write-Output $output
if (!$sent -or $output.Contains('FACTORY_RESET_FAIL') -or
    !$output.Contains('FACTORY_RESET_OK namespace=pig_ting remaining_entries=0')) {
    throw 'Factory reset not verified. Retain backup; do not erase the full flash.'
}
Write-Output 'PASS: game namespace cleared. Restore the normal game firmware now.'
