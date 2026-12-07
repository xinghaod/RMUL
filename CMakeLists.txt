cmake_minimum_required(VERSION 3.20)

project(RMUL2027Client VERSION 1.0.0 LANGUAGES CXX)

# 与 vcpkg 预编译库（protobuf / paho）保持一致的动态 CRT
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
endif()


set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Quick QuickControls2 Network Multimedia SerialPort)

qt_standard_project_setup()

qt_add_executable(RMUL2027Client
    src/main.cpp
    src/UlMatch.h
    src/UlMatch.cpp
    src/ProtocolFeed.h
    src/ProtocolFeed.cpp
    src/VideoReceiver.h
    src/VideoReceiver.cpp
    src/HevcDecoder.h
    src/HevcDecoder.cpp
    src/VideoItem.h
    src/VideoItem.cpp
    src/MqttFeed.h
    src/MqttFeed.cpp
    src/CustomControllerLink.h
    src/CustomControllerLink.cpp
    src/InputController.h
    src/InputController.cpp
)

qt_add_qml_module(RMUL2027Client
    URI RMUL
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/TopHud.qml
        qml/MapView.qml
                qml/WinOverlay.qml
        qml/OperatorView.qml
    qml/PerfSelectDialog.qml
        qml/MiniMap.qml
        qml/HudPanel.qml
        qml/HudButton.qml
            RESOURCES
        assets/field_3v3.png
        assets/robots/robot_hero.png
        assets/robots/robot_infantry.png
        assets/robots/robot_sentry.png
        assets/robots/red_hero.png
        assets/robots/red_infantry.png
        assets/robots/red_sentry.png
        assets/robots/blue_hero.png
        assets/robots/blue_infantry.png
        assets/robots/blue_sentry.png
)


# ---------------- Protobuf + Paho MQTT（2027 官方通道）----------------
find_package(Protobuf REQUIRED)
find_package(Threads REQUIRED)

set(PROTO_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/proto/robomaster.proto")
set(PROTO_OUT "${CMAKE_CURRENT_BINARY_DIR}/proto_gen")
file(MAKE_DIRECTORY "${PROTO_OUT}")

find_program(PROTOC_EXE NAMES protoc
             HINTS "G:/dev/vcpkg/installed/x64-windows/tools/protobuf"
                   "${Protobuf_DIR}/../../../tools/protobuf")
if(NOT PROTOC_EXE)
    set(PROTOC_EXE "${Protobuf_PROTOC_EXECUTABLE}")
endif()
message(STATUS "protoc: ${PROTOC_EXE}")

add_custom_command(
    OUTPUT "${PROTO_OUT}/robomaster.pb.cc" "${PROTO_OUT}/robomaster.pb.h"
    COMMAND "${PROTOC_EXE}"
            --cpp_out="${PROTO_OUT}"
            -I "${CMAKE_CURRENT_SOURCE_DIR}/src/proto"
            "${PROTO_SRC}"
    DEPENDS "${PROTO_SRC}"
    COMMENT "Generating protobuf for RMUL"
)

set(PROTO_GEN_SRC "${PROTO_OUT}/robomaster.pb.cc")

find_library(PAHO_LIB_PATH NAMES paho-mqtt3c HINTS "G:/dev/vcpkg/installed/x64-windows/lib" REQUIRED)
# protobuf 7.x 依赖 abseil
find_library(ABSL_LIB_PATH NAMES abseil_dll HINTS "G:/dev/vcpkg/installed/x64-windows/lib")
find_path(PAHO_INCLUDE_DIR MQTTClient.h HINTS "G:/dev/vcpkg/installed/x64-windows/include")

# FFmpeg（图传软解）
set(FFMPEG_ROOT "G:/dev/ffmpeg_tool/ffmpeg-master-latest-win64-gpl-shared")
find_path(FFMPEG_INCLUDE_DIR libavcodec/avcodec.h HINTS "${FFMPEG_ROOT}/include")
find_library(AVCODEC_LIB avcodec HINTS "${FFMPEG_ROOT}/lib")
find_library(AVUTIL_LIB avutil HINTS "${FFMPEG_ROOT}/lib")
find_library(SWSCALE_LIB swscale HINTS "${FFMPEG_ROOT}/lib")
target_include_directories(RMUL2027Client PRIVATE "${FFMPEG_INCLUDE_DIR}")
target_link_libraries(RMUL2027Client PRIVATE "${AVCODEC_LIB}" "${AVUTIL_LIB}" "${SWSCALE_LIB}")

target_sources(RMUL2027Client PRIVATE "${PROTO_GEN_SRC}")
target_include_directories(RMUL2027Client PRIVATE "${PROTO_OUT}" "${PAHO_INCLUDE_DIR}")
target_link_libraries(RMUL2027Client PRIVATE
    protobuf::libprotobuf "${PAHO_LIB_PATH}" "${ABSL_LIB_PATH}" Threads::Threads
)
target_compile_definitions(RMUL2027Client PRIVATE RM_HAS_MQTT=1)

target_link_libraries(RMUL2027Client PRIVATE
    Qt6::Core Qt6::Gui Qt6::Quick Qt6::QuickControls2 Qt6::Network Qt6::Multimedia Qt6::SerialPort
)

set_target_properties(RMUL2027Client PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE FALSE
)
