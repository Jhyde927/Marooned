@echo off

oxipng -o 4 --strip safe --alpha assets\*.png

for /d %%D in (assets\*) do (
    if /I not "%%~nxD"=="maps" (
        oxipng -o 4 --strip safe --alpha "%%D\*.png"
    )
)

pause