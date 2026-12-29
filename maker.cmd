@echo off
setlocal
if not defined VSCMD_VER call "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
if "%1"=="quick" goto compile
fxc /nologo /T cs_5_0 /D LIGNIN_MAKER=1 /E seedCS /O1 /Fo maker.cso age.hlsl
if errorlevel 1 exit /b 1
:compile
rc /nologo /fo batch.res batch.rc
if errorlevel 1 exit /b 1
cl /nologo /EHsc /std:c++17 /O2 /W3 /MT /DLIGNIN_MAKER main.cpp batch.res /FoMaker.obj /Fe:LigninMaker.exe /link user32.lib gdi32.lib d3d11.lib d3dcompiler.lib shell32.lib comctl32.lib /subsystem:windows
