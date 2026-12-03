# Turn the two actual framebuffer captures from --self-test into a looping demo.
$ErrorActionPreference='Stop'
Add-Type -AssemblyName PresentationCore
$screens=Join-Path $PSScriptRoot 'screenshots'
$gif=New-Object Windows.Media.Imaging.GifBitmapEncoder
foreach($frameName in @('test-2048-before.png','test-2048-after.png')) {
    $image=[Windows.Media.Imaging.BitmapFrame]::Create([Uri](Join-Path $screens $frameName))
    $meta=New-Object Windows.Media.Imaging.BitmapMetadata 'gif'
    $meta.SetQuery('/grctlext/Delay',[uint16]125)
    if ($gif.Frames.Count -eq 0) {
        $meta.SetQuery('/appext/Application',[Text.Encoding]::ASCII.GetBytes('NETSCAPE2.0'))
        $meta.SetQuery('/appext/Data',[byte[]](3,1,0,0,0))
    }
    $gif.Frames.Add([Windows.Media.Imaging.BitmapFrame]::Create($image,$null,$meta,$null))
}
$stream=[IO.File]::Create((Join-Path $screens 'demo-swipe.gif'))
try { $gif.Save($stream) } finally { $stream.Dispose() }
