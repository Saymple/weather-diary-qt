param(
 [string]$Qt='C:\Qt\6.12.1\mingw_64',
 [string]$Tools='C:\Qt\Tools',
 [string]$Build="C:\Users\$env:USERNAME\WeatherDiary-build"
)
$ErrorActionPreference='Stop'
$env:Path="$Qt\bin;$Tools\mingw1510_64\bin;$Tools\Ninja;$Tools\CMake_64\bin;$env:Path"
$root=Resolve-Path "$PSScriptRoot\.."
& cmake -S $root -B $Build -G Ninja "-DCMAKE_PREFIX_PATH=$Qt" "-DCMAKE_BUILD_TYPE=Release" "-DCMAKE_CXX_COMPILER=$Tools\mingw1510_64\bin\g++.exe"
if($LASTEXITCODE -ne 0){throw 'Ошибка CMake'}
& cmake --build $Build -j 4
if($LASTEXITCODE -ne 0){throw 'Ошибка сборки'}
& ctest --test-dir $Build --output-on-failure
if($LASTEXITCODE -ne 0){throw 'Ошибка тестов'}
& "$PSScriptRoot\deploy-windows.ps1" -Build $Build -Qt $Qt
