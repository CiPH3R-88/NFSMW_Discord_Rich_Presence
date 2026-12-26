@echo off
rem ---------------------------------------------------------------------------
rem  Generates a 32-bit Visual Studio solution in .\build and builds Release.
rem  Logs all output to the console and saves build.log to track any errors.
rem  Afterwards you can also just open build\NFSMW_Discord_RPC.sln.
rem  To copy the mod into your game scripts folder after building, add e.g.
rem     -DGAME_SCRIPTS_DIR="C:/Games/Need for Speed Most Wanted/scripts"
rem  to the cmake configure line below (delete the build folder after changing).
rem  Needs: Visual Studio 2022 or newer with "Desktop development with C++",
rem         internet not required once discord-rpc is in third_party\discord-rpc.
rem ---------------------------------------------------------------------------
setlocal
cd /d "%~dp0"

if "%~1" neq "__BUILD_EXEC__" (
    powershell -NoProfile -ExecutionPolicy Bypass -Command "$ErrorActionPreference='Continue'; & '%~f0' __BUILD_EXEC__ 2>&1 | Tee-Object -FilePath 'build.log'; exit $LASTEXITCODE"
    exit /b %ERRORLEVEL%
)

rem Use cmake from PATH, otherwise the one that ships with Visual Studio.
set "CMAKE=cmake"
where cmake >nul 2>nul
if errorlevel 1 (
    for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do (
        set "CMAKE=%%i\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
    )
)

echo ===========================================================================
echo  Starting NFSMW_Discord_RPC build...
echo ===========================================================================

"%CMAKE%" -S . -B build -A Win32 || goto :fail
"%CMAKE%" --build build --config Release --parallel || goto :fail

echo.
echo BUILD SUCCESSFUL
echo Done: Release\NFSMW_Discord_RPC.asi
rem Copy Release\NFSMW_Discord_RPC.asi and Release\discord-rpc.dll to your game's scripts\ folder.
echo Build log saved to: %~dp0build.log
exit /b 0

:fail
echo.
echo Build failed - see the messages above and inspect build.log for details.
exit /b 1
