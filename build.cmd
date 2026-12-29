@echo off
setlocal
call "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
fxc /nologo /T ps_5_0 /E ps /O1 /Fo inspect.cso inspect.hlsl
if errorlevel 1 exit /b 1
fxc /nologo /T ps_5_0 /E detailPS /O1 /Fo magnify.cso magnify.hlsl
if errorlevel 1 exit /b 1
fxc /nologo /T ps_5_0 /E shadePS /O1 /Fo shade.cso magnify.hlsl
if errorlevel 1 exit /b 1
fxc /nologo /T ps_5_0 /E cutPS /O1 /Fo cuts.cso magnify.hlsl
if errorlevel 1 exit /b 1
fxc /nologo /T ps_5_0 /E faultPS /O1 /Fo fault.cso magnify.hlsl
if errorlevel 1 exit /b 1
fxc /nologo /T cs_5_0 /E seedCS /O1 /Fo seedCS.cso age.hlsl
if errorlevel 1 exit /b 1
fxc /nologo /T cs_5_0 /E widenCS /O1 /Fo widenCS.cso age.hlsl
if errorlevel 1 exit /b 1
fxc /nologo /T cs_5_0 /E peelCS /O1 /Fo peelCS.cso age.hlsl
if errorlevel 1 exit /b 1
rc /nologo /fo batch.res batch.rc
if errorlevel 1 exit /b 1
cl /nologo /EHsc /std:c++17 /O2 /W3 /MT main.cpp batch.res /Fe:Lignin.exe /link user32.lib gdi32.lib d3d11.lib d3dcompiler.lib /subsystem:windows
if errorlevel 1 exit /b 1
call maker.cmd
