@echo off
rem Builds ..\Bin_G1\SpaceNet.exe: the launcher with the editor DLLs inside.
rem Run package_resources.py and build_g1_union.cmd first, and build.cmd of SpaceNet_Interface.
setlocal
call "%~dp0build_env.cmd" || exit /b 1
call "%~dp0find_interface.cmd" || exit /b 1
copy /y "%INTERFACE_DLL%" "%~dp0..\Bin_G1\obj\" >nul || exit /b 1
cd /d "%~dp0launcher"
if not exist obj mkdir obj
rc /nologo /d__G1 /fo obj\launcher_g1.res launcher.rc || exit /b 1
cl /nologo /D__G1 /W4 /O2 /MT /Foobj\ launcher.c obj\launcher_g1.res /Fe"%~dp0..\Bin_G1\SpaceNet.exe" /link /SUBSYSTEM:WINDOWS user32.lib || exit /b 1
echo OK: %~dp0..\Bin_G1\SpaceNet.exe
