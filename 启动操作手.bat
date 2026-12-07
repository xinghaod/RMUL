@echo off
setlocal
chcp 65001 >nul

set "ROOT=%~dp0"
set "QT=G:\dev\Qt\6.5.3\msvc2019_64"
set "FF=G:\dev\ffmpeg_tool\ffmpeg-master-latest-win64-gpl-shared"
set "EXE=%ROOT%build_rel\RMUL2027Client.exe"

if not exist "%EXE%" (
    echo [ERROR] Not found: %EXE%
    echo Please build first: run "重新编译并启动.bat"
    pause
    exit /b 1
)

set "VCPKG=G:\dev\vcpkg\installed\x64-windows"
set "PATH=%QT%\bin;%FF%\bin;%VCPKG%\bin;%PATH%"
set "QT_PLUGIN_PATH=%QT%\plugins"
set "QML2_IMPORT_PATH=%QT%\qml"

cd /d "%ROOT%build_rel"
echo Starting RMUL 2027 client...
start "" "%EXE%" --operator %*
exit /b 0