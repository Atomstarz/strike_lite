@echo off
rem Создаёт ярлыки "Strike Lite" на рабочем столе и в меню Пуск для портативной версии. Права администратора не нужны.
rem Запустите двойным щелчком из папки с StrikeLite.exe. Чтобы убрать ярлыки - просто удалите их.
setlocal
set "EXE=%~dp0StrikeLite.exe"
if not exist "%EXE%" (echo Не найден StrikeLite.exe рядом с этим файлом & pause & exit /b 1)
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
 "$s=New-Object -ComObject WScript.Shell; $dirs=@([Environment]::GetFolderPath('Desktop'),(Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs')); foreach($d in $dirs){ $l=$s.CreateShortcut((Join-Path $d 'Strike Lite.lnk')); $l.TargetPath='%EXE%'; $l.WorkingDirectory='%~dp0'; $l.IconLocation='%EXE%,0'; $l.Description='Strike Lite'; $l.Save() }"
echo Готово: ярлыки на рабочем столе и в меню Пуск.
pause
