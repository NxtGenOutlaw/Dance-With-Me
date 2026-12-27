@echo off
rem Builds build\DanceWithMe.asi. Needs Visual Studio 2022 or newer with "Desktop development with C++".
setlocal
cd /d "%~dp0"
set "VSW=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VS="
if exist "%VSW%" for /f "usebackq delims=" %%i in (`"%VSW%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS echo Visual Studio with C++ was not found. & exit /b 1
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
if not exist build mkdir build
set S=sdk\vicehook-0.27.0
cl /nologo /std:c++17 /O2 /MT /EHsc /utf-8 /DNOMINMAX /W4 /WX /LD /I%S%\inc /Isdk\kerosene-addon-1.3 src\plugin.cpp /Fo:build\ /Fe:build\DanceWithMe.asi /link %S%\lib\ViceHook.lib || exit /b 1
echo Built: build\DanceWithMe.asi
