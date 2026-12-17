@echo off
rem Builds ..\Bin_G2A\SpaceNet.exe and puts the editor DLLs next to it, into the folder SpaceNet.
rem Run package_resources.py and build_g2a_union.cmd first, and build.cmd of SpaceNet_Interface.
setlocal
call "%~dp0build_env.cmd" || exit /b 1
call "%~dp0find_interface.cmd" || exit /b 1
if not exist "%~dp0..\Bin_G2A\SpaceNet" mkdir "%~dp0..\Bin_G2A\SpaceNet"
copy /y "%INTERFACE_DLL%" "%~dp0..\Bin_G2A\SpaceNet\" >nul || exit /b 1
copy /y "%~dp0..\Bin_G2A\obj\SpaceNet_Union.dll" "%~dp0..\Bin_G2A\SpaceNet\" >nul || exit /b 1
cd /d "%~dp0launcher"
if not exist obj mkdir obj
rc /nologo /fo obj\launcher_g2a.res launcher.rc || exit /b 1
cl /nologo /D__G2A /W4 /O2 /MT /Foobj\ launcher.c obj\launcher_g2a.res /Fe"%~dp0..\Bin_G2A\SpaceNet.exe" /link /SUBSYSTEM:WINDOWS user32.lib || exit /b 1
echo OK: %~dp0..\Bin_G2A\SpaceNet.exe
