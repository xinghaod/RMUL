@echo off
setlocal
set "ROOT=%~dp0"
set "QT=G:\dev\Qt\6.5.3\msvc2019_64"
set "FF=G:\dev\ffmpeg_tool\ffmpeg-master-latest-win64-gpl-shared"
set "VCPKG=G:\dev\vcpkg\installed\x64-windows"
set "EXE=%ROOT%build_rel\RMUL2027Client.exe"

set "PATH=%QT%\bin;%FF%\bin;%VCPKG%\bin;%PATH%"
set "QT_PLUGIN_PATH=%QT%\plugins"
set "QML2_IMPORT_PATH=%QT%\qml"

set "RM_UL_MODE=live"
set "RM_UL_MATCH=duel"

cd /d "%ROOT%build_rel"
start "" "%EXE%"
