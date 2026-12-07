@echo off
setlocal
chcp 65001 >nul

set "ROOT=%~dp0"
set "QT=G:\dev\Qt\6.5.3\msvc2019_64"
set "FF=G:\dev\ffmpeg_tool\ffmpeg-master-latest-win64-gpl-shared"

echo === Building RMUL 2027 client ===
call "G:\dev\rm26-env.bat" >nul 2>&1
cmake --build "%ROOT%build_rel" --parallel 8
if errorlevel 1 (
    echo [ERROR] Build failed.
    pause
    exit /b 1
)

set "VCPKG=G:\dev\vcpkg\installed\x64-windows"
set "PATH=%QT%\bin;%FF%\bin;%VCPKG%\bin;%PATH%"
set "QT_PLUGIN_PATH=%QT%\plugins"
set "QML2_IMPORT_PATH=%QT%\qml"
cd /d "%ROOT%build_rel"
echo Build OK. Starting...
start "" "%ROOT%build_rel\RMUL2027Client.exe" %*
exit /b 0