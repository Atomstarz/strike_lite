# Windows-нативная релизная сборка (Visual Studio 2022 Build Tools + CMake).  Запуск:  powershell -ExecutionPolicy Bypass -File scripts\build_release.ps1
# Результат: dist\StrikeLite-<версия>-windows-x64-portable.zip (+ setup.exe, если установлен NSIS: https://nsis.sourceforge.io)
$ErrorActionPreference = "Stop"
Set-Location (Join-Path $PSScriptRoot "..")
$version = (Select-String -Path CMakeLists.txt -Pattern '^project\(StrikeLite VERSION ([0-9.]+)').Matches[0].Groups[1].Value
$dist = Join-Path $PWD "dist"; $stage = Join-Path $dist "_stage\StrikeLite"
Remove-Item -Recurse -Force (Join-Path $dist "_stage") -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $stage | Out-Null
Write-Host "== Strike Lite $version (MSVC) =="

cmake -S . -B build-msvc -G "Visual Studio 17 2022" -A x64 -DBUILD_MOVEMENT_TEST=OFF
cmake --build build-msvc --config Release --target game

Copy-Item build-msvc\Release\game.exe (Join-Path $stage "StrikeLite.exe")
Copy-Item -Recurse assets (Join-Path $stage "assets")
Copy-Item resources\icon.png $stage
Copy-Item packaging\windows\README.txt $stage

$nsis = Get-Command makensis -ErrorAction SilentlyContinue
if ($nsis) {
  & makensis -V2 "-DVERSION=$version" "-DSTAGE=$stage" "-DICON=$PWD\resources\icon.ico" `
    "-DOUTFILE=$dist\StrikeLite-$version-windows-x64-setup.exe" packaging\windows\installer.nsi
} else { Write-Host "!! makensis не найден - установщик пропущен" }

"Портативный режим: настройки и логи лежат в папке data рядом с StrikeLite.exe." | Set-Content (Join-Path $stage "portable.txt")
Copy-Item packaging\windows\Create-Shortcuts.bat $stage
Compress-Archive -Force -Path $stage -DestinationPath (Join-Path $dist "StrikeLite-$version-windows-x64-portable.zip")
Remove-Item -Recurse -Force (Join-Path $dist "_stage")

Get-ChildItem $dist -Filter "StrikeLite-*" | ForEach-Object {
  "{0}  {1}" -f (Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower(), $_.Name
} | Set-Content (Join-Path $dist "SHA256SUMS.txt")
Get-Content (Join-Path $dist "SHA256SUMS.txt")
