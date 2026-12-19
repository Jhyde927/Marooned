@echo off
if exist Marooned rd /S /Q Marooned
if exist Marooned_Win64.zip del /S /Q Marooned_Win64.zip

mkdir Marooned
mkdir Marooned\assets
mkdir Marooned\mods

make

xcopy /s /e dlls\win64 Marooned\
xcopy /s /e /i /y /q mods Marooned\mods\
xcopy /s /e /i /y /q assets Marooned\assets\
copy Marooned.exe Marooned\
copy credits.txt Marooned\

powershell Compress-Archive -Path Marooned -DestinationPath Marooned_Win64.zip -Force
rd /S /Q Marooned
