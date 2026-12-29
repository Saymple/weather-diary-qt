param(
 [Parameter(Mandatory=$true)][string]$Build,
 [Parameter(Mandatory=$true)][string]$Qt,
 [string]$Output = "$PSScriptRoot\..\dist\windows"
)
$ErrorActionPreference='Stop'
$exe=Join-Path $Build 'WeatherDiary.exe'
if(-not (Test-Path -LiteralPath $exe)){throw "Сначала соберите Release"}
New-Item -ItemType Directory -Force -Path $Output | Out-Null
Copy-Item -LiteralPath $exe -Destination $Output
& (Join-Path $Qt 'bin\windeployqt.exe') --release --compiler-runtime --no-translations (Join-Path $Output 'WeatherDiary.exe')
if($LASTEXITCODE -ne 0){throw 'windeployqt завершился с ошибкой'}
if(-not (Test-Path -LiteralPath (Join-Path $Output 'sqldrivers\qsqlite.dll'))){throw 'Нет SQLite plugin'}
Write-Host "Дистрибутив: $Output"
