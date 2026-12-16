@echo off
rem Builds SpacerUnionNet.dll for Gothic 2 Night of the Raven 2.6 (__G2A) with MSVC v143.
rem SDK is the folder with Union\v1.0l and DirectX7; set your own one in build_local.cmd.
rem /MD is required: Union patches __RTDynamicCast in vcruntime140.dll. With /MT every
rem dynamic_cast to an engine class fails (waynet, copy/paste and much more break).
setlocal
call "%~dp0build_env.cmd" || exit /b 1
if not defined SDK set "SDK=%ALLUSERSPROFILE%\Union\SDK"
set "P=%~dp0SpaceNet_Union"
set "BIN=%~dp0..\Bin_G2A"
set "OBJ=%BIN%\obj"
if not exist "%OBJ%" mkdir "%OBJ%"
cd /d "%P%"
set INC=/I. /Ivdfs /IZenGin\Gothic_UserAPI /I"%SDK%\Union\v1.0l\Include" /I"%SDK%\DirectX7\include"
rc /nologo /fo"%OBJ%\resource.res" resource.rc || exit /b 1
cl /nologo /c /MP /W1 /O2 /Oi /Gy /MD /EHsc /Zi /Fd"%OBJ%\vc.pdb" /Fo"%OBJ%\\" %INC% /DWIN32 /DNDEBUG /D_WINDOWS /D_USRDLL /DGOTHICPLUGIN_EXPORTS /D_MBCS /D_WINDLL /D__G2A DllMain.cpp Interface.cpp gizmo.c ZenGin\Gothic_II_Addon\*.cpp || exit /b 1
link /nologo /DLL /MACHINE:X86 /DEBUG /OPT:REF /OPT:ICF /OUT:"%OBJ%\SpacerUnionNet.dll" /PDB:"%OBJ%\SpacerUnionNet.pdb" /LIBPATH:vdfs /LIBPATH:"%SDK%\Union\v1.0l\Lib" /LIBPATH:"%SDK%\DirectX7\lib" "%OBJ%\*.obj" "%OBJ%\resource.res" kernel32.lib user32.lib gdi32.lib advapi32.lib shell32.lib ole32.lib oleaut32.lib || exit /b 1
echo OK: %OBJ%\SpacerUnionNet.dll
