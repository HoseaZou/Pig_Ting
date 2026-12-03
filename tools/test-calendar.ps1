$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$compiler = Get-Command g++ -ErrorAction SilentlyContinue
$compilerPath = if ($compiler) { $compiler.Source } else { 'D:\MinGW\bin\g++.exe' }
$exe = Join-Path $project 'simulator\build\calendar-regression.exe'
& $compilerPath '-std=c++17' '-O0' '-Wall' '-Wextra' '-Wno-unused-parameter' '-finput-charset=UTF-8' '-fexec-charset=UTF-8' '-static' "-I$project\simulator\include" (Join-Path $PSScriptRoot 'calendar-regression.cpp') (Join-Path $project 'simulator\desktop.cpp') '-o' $exe '-lgdi32' '-luser32' '-lwinmm' '-lgdiplus'
if ($LASTEXITCODE -ne 0) { throw 'Calendar regression build failed' }
Push-Location $project
try {
    & $exe
    if ($LASTEXITCODE -ne 0) { throw 'Calendar regression failed' }
} finally { Pop-Location }
