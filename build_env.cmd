@echo off
rem Common part of the build scripts: personal settings and the MSVC x86 environment.
rem build_local.cmd is not stored in git, it may contain for example:
rem     set "SDK=D:\Union SDK"
if exist "%~dp0build_local.cmd" call "%~dp0build_local.cmd"
set "PATH=%PATH%;%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
set "VSDIR="
for /f "usebackq delims=" %%i in (`vswhere.exe -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR echo Visual Studio with the C++ tools was not found & exit /b 1
call "%VSDIR%\VC\Auxiliary\Build\vcvars32.bat" >nul
