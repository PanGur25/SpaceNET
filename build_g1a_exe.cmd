@echo off
rem Builds ..\Bin_G1A\SpaceNet.exe: the launcher with the editor DLLs inside.
rem Run package_resources.py and build_g1a_union.cmd first, and build.cmd of SpaceNet_Interface.
setlocal
call "%~dp0build_env.cmd" || exit /b 1
call "%~dp0find_interface.cmd" || exit /b 1
copy /y "%INTERFACE_DLL%" "%~dp0..\Bin_G1A\obj\" >nul || exit /b 1
cd /d "%~dp0launcher"
if not exist obj mkdir obj
rc /nologo /d__G1A /fo obj\launcher_g1a.res launcher.rc || exit /b 1
cl /nologo /D__G1A /W4 /O2 /MT /Foobj\ launcher.c obj\launcher_g1a.res /Fe"%~dp0..\Bin_G1A\SpaceNet.exe" /link /SUBSYSTEM:WINDOWS user32.lib || exit /b 1
echo OK: %~dp0..\Bin_G1A\SpaceNet.exe
