@echo off
setlocal
cd /d "%~dp0"

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo Visual Studio Installer or vswhere.exe was not found.
    exit /b 1
)

for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSINSTALL=%%i"
if not defined VSINSTALL (
    echo Visual Studio C++ build tools were not found.
    exit /b 1
)

call "%VSINSTALL%\Common7\Tools\VsDevCmd.bat" -arch=x64
if errorlevel 1 exit /b %errorlevel%

set "WINSDKROOT=%ProgramFiles(x86)%\Windows Kits\10"
for /f "delims=" %%i in ('dir /b /ad /o:n "%WINSDKROOT%\Include\10.*" 2^>nul') do set "WINSDKVER=%%i"
if not defined WINSDKVER (
    echo Windows 10 or 11 SDK was not found.
    exit /b 1
)
set "INCLUDE=%VCToolsInstallDir%include;%WINSDKROOT%\Include\%WINSDKVER%\ucrt;%WINSDKROOT%\Include\%WINSDKVER%\shared;%WINSDKROOT%\Include\%WINSDKVER%\um;%WINSDKROOT%\Include\%WINSDKVER%\winrt;%WINSDKROOT%\Include\%WINSDKVER%\cppwinrt"
set "LIB=%VCToolsInstallDir%lib\x64;%WINSDKROOT%\Lib\%WINSDKVER%\ucrt\x64;%WINSDKROOT%\Lib\%WINSDKVER%\um\x64"
set "RCEXE=%WINSDKROOT%\bin\%WINSDKVER%\x64\rc.exe"
if not exist "%RCEXE%" (
    echo Windows SDK resource compiler was not found.
    exit /b 1
)

if not exist "release" mkdir "release"
set "OUTPUT_EXE=release\MinecraftServerTracker.exe"
if /i "%~1"=="test" set "OUTPUT_EXE=release\MinecraftServerTracker-update-square-test.exe"
"%RCEXE%" /nologo /fo app_icon.res app_icon.rc
if errorlevel 1 exit /b %errorlevel%

cl /nologo /std:c++17 /EHsc /O2 /GL /MT /GS /sdl /guard:cf /DNDEBUG /DUNICODE /D_UNICODE /utf-8 /Fe:%OUTPUT_EXE% main.cpp app_icon.res ws2_32.lib gdi32.lib user32.lib gdiplus.lib crypt32.lib ole32.lib winhttp.lib comctl32.lib shell32.lib propsys.lib shlwapi.lib uuid.lib runtimeobject.lib advapi32.lib /link /SUBSYSTEM:WINDOWS /DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /guard:cf /CETCOMPAT /DEPENDENTLOADFLAG:0x800 /OPT:REF /OPT:ICF /RELEASE
exit /b %errorlevel%
