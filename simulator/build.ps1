param([switch]$Test, [switch]$Launch, [switch]$Demo)
$ErrorActionPreference = 'Stop'
$node = Get-Command node -ErrorAction SilentlyContinue
if (-not $node) { throw 'Node.js is required to generate customization assets.' }
& $node.Source (Join-Path $PSScriptRoot '..\customization\generate.mjs')
if ($LASTEXITCODE -ne 0) { throw 'Customization validation failed. Fix customization/pig.json first.' }
& $node.Source (Join-Path $PSScriptRoot '..\customization\music.mjs')
if ($LASTEXITCODE -ne 0) { throw 'Music validation failed. Fix customization/songs.json first.' }
$compiler = Get-Command g++ -ErrorAction SilentlyContinue
if (-not $compiler -and (Test-Path -LiteralPath 'D:\MinGW\bin\g++.exe')) {
    $compiler = Get-Item -LiteralPath 'D:\MinGW\bin\g++.exe'
}
if (-not $compiler) { throw 'MinGW-w64 g++ is required. Add its bin directory to PATH.' }
$compilerPath = if ($compiler.Source) { $compiler.Source } else { $compiler.FullName }
$buildDir = Join-Path $PSScriptRoot 'build'
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null
$exe = Join-Path $buildDir 'PigTingSimulator.exe'
$running = Get-Process -Name 'PigTingSimulator*' -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe }
if ($running) {
    $exe = Join-Path $buildDir ('PigTingSimulator-' + (Get-Date -Format 'yyyyMMdd-HHmmss') + '.exe')
    Write-Host 'Existing simulator is running; building a separate executable.'
}
& $compilerPath '-std=c++17' '-O2' '-Wall' '-Wextra' '-Wno-unused-parameter' '-finput-charset=UTF-8' '-fexec-charset=UTF-8' '-static' '-static-libgcc' '-static-libstdc++' "-I$PSScriptRoot\include" (Join-Path $PSScriptRoot 'main.cpp') (Join-Path $PSScriptRoot 'desktop.cpp') '-o' $exe '-lgdi32' '-luser32' '-lwinmm' '-lgdiplus'
if ($LASTEXITCODE -ne 0) { throw 'Simulator build failed. Close the running simulator before rebuilding.' }
Write-Host "Built: $exe"
if ($Test) {
    $pantryCheck=Join-Path $buildDir 'snack-stock-regression.exe'
    & $compilerPath '-std=c++17' '-Wall' '-Wextra' '-static' '-finput-charset=UTF-8' '-fexec-charset=UTF-8' (Join-Path $PSScriptRoot '..\tools\snack-stock-regression.cpp') '-o' $pantryCheck
    if ($LASTEXITCODE -ne 0) { throw 'Pantry regression build failed.' }
    & $pantryCheck
    if ($LASTEXITCODE -ne 0) { throw 'Pantry save/rollback regression failed.' }
    & $exe '--self-test'
    if ($LASTEXITCODE -ne 0) { throw 'Simulator tests failed.' }
}
if ($Launch) { Start-Process -FilePath $exe }
if ($Demo) { Start-Process -FilePath $exe -ArgumentList '--demo' }
