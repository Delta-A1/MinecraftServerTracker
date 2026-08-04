@echo off
setlocal
cd /d "%~dp0"

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" exit /b 1
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSINSTALL=%%i"
if not defined VSINSTALL exit /b 1
call "%VSINSTALL%\Common7\Tools\VsDevCmd.bat" -arch=x64
if errorlevel 1 exit /b %errorlevel%

set "WINSDKROOT=%ProgramFiles(x86)%\Windows Kits\10"
for /f "delims=" %%i in ('dir /b /ad /o:n "%WINSDKROOT%\Include\10.*" 2^>nul') do set "WINSDKVER=%%i"
if not defined WINSDKVER exit /b 1
set "INCLUDE=%VCToolsInstallDir%include;%WINSDKROOT%\Include\%WINSDKVER%\ucrt;%WINSDKROOT%\Include\%WINSDKVER%\shared;%WINSDKROOT%\Include\%WINSDKVER%\um;%WINSDKROOT%\Include\%WINSDKVER%\winrt;%WINSDKROOT%\Include\%WINSDKVER%\cppwinrt"
set "LIB=%VCToolsInstallDir%lib\x64;%WINSDKROOT%\Lib\%WINSDKVER%\ucrt\x64;%WINSDKROOT%\Lib\%WINSDKVER%\um\x64"
set "RCEXE=%WINSDKROOT%\bin\%WINSDKVER%\x64\rc.exe"
if not exist "%RCEXE%" exit /b 1

"%RCEXE%" /nologo /fo app_icon.res app_icon.rc
if errorlevel 1 exit /b %errorlevel%
cl /nologo /std:c++17 /EHsc /O2 /GL /MT /GS /sdl /guard:cf /DNDEBUG /DPORTABLE_CONFIG /DUNICODE /D_UNICODE /utf-8 /Fe:MinecraftServerTracker-Portable.exe main.cpp app_icon.res ws2_32.lib gdi32.lib user32.lib gdiplus.lib crypt32.lib ole32.lib winhttp.lib comctl32.lib shell32.lib propsys.lib shlwapi.lib uuid.lib runtimeobject.lib advapi32.lib /link /SUBSYSTEM:WINDOWS /DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /guard:cf /CETCOMPAT /OPT:REF /OPT:ICF /RELEASE
exit /b %errorlevel%
