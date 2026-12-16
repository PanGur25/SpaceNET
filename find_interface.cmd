@echo off
rem Finds SpacerUnionInterface.dll, the result of build.cmd of the repository SpaceNet_Interface.
rem It is looked for next to this repository; another folder is set in build_local.cmd:
rem     set "INTERFACE=D:\SpaceNet_Interface"
set "INTERFACE_DLL="
set "DLL_PATH=SpaceNet_Interface\bin\x86\Release\SpacerUnionInterface.dll"
if defined INTERFACE (
    if exist "%INTERFACE%\%DLL_PATH%" set "INTERFACE_DLL=%INTERFACE%\%DLL_PATH%"
) else (
    for %%i in (SpaceNet_Interface-master SpaceNet_Interface) do if exist "%~dp0..\%%i\%DLL_PATH%" set "INTERFACE_DLL=%~dp0..\%%i\%DLL_PATH%"
)
if not defined INTERFACE_DLL echo SpacerUnionInterface.dll was not found: run build.cmd of SpaceNet_Interface & exit /b 1
exit /b 0
