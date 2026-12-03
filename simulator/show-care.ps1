# Run build.ps1 -Test with PIG_TING_RECORD_CARE=1, then pass its isolated test directory.
param([Parameter(Mandatory=$true)][string]$TestData)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName PresentationCore
$screens=Join-Path $PSScriptRoot 'screenshots'
foreach ($scene in 'market','bath','wake','pastry') {
    $dir=Join-Path $TestData ($scene+'-frames')
    if (!(Test-Path -LiteralPath $dir)) {continue}
    $frames=@(Get-ChildItem -LiteralPath $dir -Filter '*.png' | Sort-Object Name)
    if ($frames.Count -lt 2) { throw "No animation recorded in $dir" }
    $gif=New-Object Windows.Media.Imaging.GifBitmapEncoder
    foreach ($frame in $frames) {
        $image=[Windows.Media.Imaging.BitmapFrame]::Create([Uri]$frame.FullName)
        $meta=New-Object Windows.Media.Imaging.BitmapMetadata 'gif'
        $meta.SetQuery('/grctlext/Delay',[uint16]11)
        if ($gif.Frames.Count -eq 0) {
            $meta.SetQuery('/appext/Application',[Text.Encoding]::ASCII.GetBytes('NETSCAPE2.0'))
            $meta.SetQuery('/appext/Data',[byte[]](3,1,0,0,0))
        }
        $gif.Frames.Add([Windows.Media.Imaging.BitmapFrame]::Create($image,$null,$meta,$null))
    }
    $path=Join-Path $screens ("demo-$scene.gif")
    $stream=[IO.File]::Create($path)
    try { $gif.Save($stream) } finally { $stream.Dispose() }
    Write-Host "$path ($($frames.Count) frames)"
}
