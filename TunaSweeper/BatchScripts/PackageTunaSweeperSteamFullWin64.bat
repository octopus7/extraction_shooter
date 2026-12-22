@echo off
setlocal EnableExtensions DisableDelayedExpansion

set "PROJECT_FILE=%~dp0..\TunaSweeper.uproject"
set "TARGET_NAME=TunaSweeper"
set "CUSTOM_CONFIG=Full"
set "DISPLAY_NAME=TunaSweeper Steam Full"
set "BUILD_FLAVOR_DATA=%~dp0..\BuildScripts\BuildFlavorData.ps1"

set "CONFIGURATION=%~1"
if "%CONFIGURATION%"=="" set "CONFIGURATION=Shipping"
if /I not "%CONFIGURATION%"=="Development" if /I not "%CONFIGURATION%"=="Shipping" (
    echo Usage: %~nx0 [Development^|Shipping]
    exit /b 2
)
rem WARNING: Development is local only. NEVER use the Shipping depot for its archive or ZIP.
rem Both build modes clear SteamDevelopment, including the previous ZIP.
if defined TUNA_STEAM_BUILD_LOCK goto locked
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0..\BuildScripts\SteamPackage.ps1" -Action "%CONFIGURATION%"
exit /b %ERRORLEVEL%
:locked
if /I not "%TUNA_STEAM_BUILD_LOCK%"=="%CONFIGURATION%" exit /b 2
set "ARCHIVE_DIR=%~dp0..\Builds\Steam\Full"
if /I "%CONFIGURATION%"=="Development" set "ARCHIVE_DIR=%~dp0..\Builds\SteamDevelopment"

set "UE_ROOT=%UE_5_8_ROOT%"
if "%UE_ROOT%"=="" set "UE_ROOT=C:\Program Files\Epic Games\UE_5.8"

set "RUN_UAT=%UE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat"
if not exist "%RUN_UAT%" set "RUN_UAT=%UE_ROOT%\Build\BatchFiles\RunUAT.bat"

if not exist "%PROJECT_FILE%" (
    echo Project file not found: "%PROJECT_FILE%"
    exit /b 1
)

if not exist "%RUN_UAT%" (
    echo Unreal RunUAT.bat not found.
    echo Checked UE root: "%UE_ROOT%"
    echo Set UE_5_8_ROOT to your Unreal Engine 5.8 install directory and run again.
    exit /b 1
)

powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0..\BuildScripts\ValidateQuestTranslations.ps1" -Flavor Full
if errorlevel 1 exit /b %ERRORLEVEL%

powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%BUILD_FLAVOR_DATA%" -Mode PrepareMain
if errorlevel 1 exit /b %ERRORLEVEL%

set "ARCHIVE_PLATFORM_DIR=%ARCHIVE_DIR%\Windows"
if exist "%ARCHIVE_PLATFORM_DIR%" (
    echo Removing stale packaged output: "%ARCHIVE_PLATFORM_DIR%"
    rmdir /s /q "%ARCHIVE_PLATFORM_DIR%"
    if exist "%ARCHIVE_PLATFORM_DIR%" (
        echo Failed to remove stale packaged output.
        exit /b 1
    )
)

echo Cooking and packaging %DISPLAY_NAME% Win64 %CONFIGURATION%
echo Target: "%TARGET_NAME%"
echo Project: "%PROJECT_FILE%"
echo Unreal: "%RUN_UAT%"
echo Output: "%ARCHIVE_DIR%"
echo.

call "%RUN_UAT%" BuildCookRun ^
    -project="%PROJECT_FILE%" ^
    -noP4 ^
    -target=%TARGET_NAME% ^
    -customconfig=%CUSTOM_CONFIG% ^
    -AdditionalCookerOptions=-CustomConfig=%CUSTOM_CONFIG% ^
    -platform=Win64 ^
    -clientconfig=%CONFIGURATION% ^
    -serverconfig=%CONFIGURATION% ^
    -build ^
    -cook ^
    -stage ^
    -package ^
    -pak ^
    -iostore ^
    -compressed ^
    -prereqs ^
    -archive ^
    -archivedirectory="%ARCHIVE_DIR%" ^
    -unattended ^
    -utf8output
set "PACKAGE_EXIT_CODE=%ERRORLEVEL%"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%BUILD_FLAVOR_DATA%" -Mode Clean
if not "%ERRORLEVEL%"=="0" if "%PACKAGE_EXIT_CODE%"=="0" set "PACKAGE_EXIT_CODE=%ERRORLEVEL%"
if "%PACKAGE_EXIT_CODE%"=="0" (
    for %%I in ("%RUN_UAT%") do powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0..\BuildScripts\ValidateSteamFullLootClasses.ps1" -PackageRoot "%ARCHIVE_PLATFORM_DIR%" -UnrealPak "%%~dpI..\..\Binaries\Win64\UnrealPak.exe"
    if errorlevel 1 set "PACKAGE_EXIT_CODE=1"
)
if "%PACKAGE_EXIT_CODE%"=="0" (
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0..\BuildScripts\ValidateMovementCheatPackage.ps1" -PackageRoot "%ARCHIVE_PLATFORM_DIR%"
    if errorlevel 1 set "PACKAGE_EXIT_CODE=1"
)

echo.
if "%PACKAGE_EXIT_CODE%"=="0" (
    echo Package succeeded.
    echo Output: "%ARCHIVE_PLATFORM_DIR%"
) else (
    echo Package failed with exit code %PACKAGE_EXIT_CODE%.
)

exit /b %PACKAGE_EXIT_CODE%
