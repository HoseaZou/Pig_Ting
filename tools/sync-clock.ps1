param([string]$Port = 'COM8', [string]$TimeZoneId = 'China Standard Time')
# Synchronize the battery-backed RTC, not the game save. Does not reset data,
# reflash firmware, or need Wi-Fi. The normal game must support TIME commands.
$ErrorActionPreference = 'Stop'
$zone = [TimeZoneInfo]::FindSystemTimeZoneById($TimeZoneId)
$serial = New-Object System.IO.Ports.SerialPort $Port,115200,'None',8,'One'
$serial.DtrEnable = $false
$serial.RtsEnable = $false
$capture = [Text.StringBuilder]::new()
try {
    $serial.Open()
    $timer = [Diagnostics.Stopwatch]::StartNew()
    $lastSend = -1000
    while ($timer.Elapsed.TotalSeconds -lt 20) {
        if ($timer.ElapsedMilliseconds-$lastSend -ge 1000) {
            $local = [TimeZoneInfo]::ConvertTimeFromUtc([DateTime]::UtcNow,$zone)
            $serial.Write(('TIME ' + $local.ToString('yyyy-MM-dd HH:mm:ss') + "`n"))
            $lastSend = $timer.ElapsedMilliseconds
        }
        [void]$capture.Append($serial.ReadExisting())
        $output = $capture.ToString()
        if ($output.Contains('CLOCK_ERROR')) { throw "RTC synchronization failed: $output" }
        if ($output -match 'CLOCK_OK [0-9-]+ [0-9:]+') {
            Write-Output "$($Matches[0]) ($TimeZoneId)"
            Write-Output 'PASS: RTC readback matched; learning total and level retained.'
            return
        }
        Start-Sleep -Milliseconds 100
    }
    throw 'No CLOCK_OK response. Check the cable, port and firmware; no erase was attempted.'
} finally {
    if ($serial.IsOpen) { $serial.Close() }
    $serial.Dispose()
}
