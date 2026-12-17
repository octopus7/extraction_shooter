@echo off
setlocal
if not defined VSCMD_VER call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b %ERRORLEVEL%
set "OUT=%~dp0..\..\TunaSweeper\Intermediate\SteamTests"
if not exist "%OUT%" mkdir "%OUT%"
cl /nologo /EHsc /W4 /WX /std:c++17 /utf-8 "%~dp0SteamStartupTests.cpp" /Fo"%OUT%\SteamStartupTests.obj" /Fe"%OUT%\SteamStartupTests.exe"
if errorlevel 1 exit /b %ERRORLEVEL%
"%OUT%\SteamStartupTests.exe"
exit /b %ERRORLEVEL%
