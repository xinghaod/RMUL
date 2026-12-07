@echo off
setlocal

set "ROOT=%~dp0"
set "QT=G:\dev\Qt\6.5.3\msvc2019_64"
set "FF=G:\dev\ffmpeg_tool\ffmpeg-master-latest-win64-gpl-shared"
set "VCPKG=G:\dev\vcpkg\installed\x64-windows"
set "EXE=%ROOT%build_rel\RMUL2027Client.exe"

set "SRV_IP=%~1"
if "%SRV_IP%"=="" set "SRV_IP=192.168.12.1"
set "SRV_PORT=3333"
set "VIDEO_PORT=3334"

set "RM_UL_MQTT_URI=tcp://%SRV_IP%:%SRV_PORT%"
set "RM_UL_VIDEO_PORT=%VIDEO_PORT%"
set "PATH=%QT%\bin;%FF%\bin;%VCPKG%\bin;%PATH%"
set "QT_PLUGIN_PATH=%QT%\plugins"
set "QML2_IMPORT_PATH=%QT%\qml"

echo [RMUL] server  : %SRV_IP%:%SRV_PORT% (MQTT)
echo [RMUL] video   : UDP %VIDEO_PORT%
echo.

cd /d "%ROOT%build_rel"
start "" "%EXE%" --operator %2 %3 %4
exit /b 0
