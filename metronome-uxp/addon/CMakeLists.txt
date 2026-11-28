# Copyright (C) 2026 Lucas Ho
# SPDX-License-Identifier: AGPL-3.0-or-later

cmake_minimum_required(VERSION 3.20)

# Oldest macOS the addon must load on (Premiere Pro 26.x minimum). Must be set
# before project(); Essentia is built with the same target by
# scripts/build-essentia-macos.sh.
set(CMAKE_OSX_DEPLOYMENT_TARGET "14.0" CACHE STRING "Minimum macOS version")

project(metronome-addon CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Path to a static Essentia install (include/ + lib/libessentia.a).
# Build it with scripts/build-essentia-macos.sh (one prefix per arch on macOS),
# or point at your own.
if(APPLE)
    if(CMAKE_OSX_ARCHITECTURES STREQUAL "x86_64")
        set(_ESSENTIA_ARCH "x86_64")
    else()
        set(_ESSENTIA_ARCH "arm64")
    endif()
    set(_ESSENTIA_DEFAULT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/third_party/essentia-install-${_ESSENTIA_ARCH}")
else()
    set(_ESSENTIA_DEFAULT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/third_party/essentia-install")
endif()
set(ESSENTIA_ROOT "${_ESSENTIA_DEFAULT_ROOT}"
    CACHE PATH "Prefix where Essentia (static) is installed")

if(NOT EXISTS "${ESSENTIA_ROOT}/include/essentia/essentia.h")
    message(FATAL_ERROR
        "Essentia not found at ESSENTIA_ROOT=${ESSENTIA_ROOT}.\n"
        "Run scripts/build-essentia-macos.sh first, or pass "
        "-DESSENTIA_ROOT=/path/to/essentia-install")
endif()

add_library(metronome-addon MODULE
    src/module.cpp
    src/AudioDecoder.cpp
    src/BeatAnalyzer.cpp
    src/utilities/UxpAddon.cpp
    src/utilities/UxpTask.cpp
    src/utilities/UxpValue.cpp
)

# UXP loads the module by its literal file name from the manifest.
set_target_properties(metronome-addon PROPERTIES
    PREFIX ""
    SUFFIX ".uxpaddon"
    OUTPUT_NAME "metronome-addon"
)

find_package(Eigen3 REQUIRED NO_MODULE)

target_include_directories(metronome-addon PRIVATE
    src
    "${ESSENTIA_ROOT}/include"
)
target_link_libraries(metronome-addon PRIVATE Eigen3::Eigen)

find_library(ESSENTIA_LIB essentia PATHS "${ESSENTIA_ROOT}/lib" NO_DEFAULT_PATH)
if(NOT ESSENTIA_LIB)
    message(FATAL_ERROR "libessentia not found in ${ESSENTIA_ROOT}/lib")
endif()
target_link_libraries(metronome-addon PRIVATE "${ESSENTIA_LIB}")

if(APPLE)
    target_link_libraries(metronome-addon PRIVATE
        "-framework AudioToolbox"
        "-framework CoreFoundation"
        "-framework CoreAudio"
        "-framework Accelerate"
    )
elseif(WIN32)
    target_link_libraries(metronome-addon PRIVATE
        mfplat mfreadwrite mfuuid propsys ole32
    )
endif()

# Smoke test of the decoder + beat tracker on a generated click track (no
# Premiere needed). CI runs it on Windows: -DMETRONOME_BUILD_TESTS=ON.
option(METRONOME_BUILD_TESTS "Build the native engine smoke test" OFF)
if(METRONOME_BUILD_TESTS)
    add_executable(beat_smoke tests/beat_smoke.cpp src/AudioDecoder.cpp src/BeatAnalyzer.cpp)
    get_target_property(_addon_includes metronome-addon INCLUDE_DIRECTORIES)
    get_target_property(_addon_libs metronome-addon LINK_LIBRARIES)
    target_include_directories(beat_smoke PRIVATE ${_addon_includes})
    target_link_libraries(beat_smoke PRIVATE ${_addon_libs})
endif()

# Drop the built addon straight into the plugin's per-platform folder.
if(APPLE)
    if(CMAKE_OSX_ARCHITECTURES STREQUAL "x86_64")
        set(ADDON_DEST "${CMAKE_CURRENT_SOURCE_DIR}/../plugin/mac/x64")
    else()
        set(ADDON_DEST "${CMAKE_CURRENT_SOURCE_DIR}/../plugin/mac/arm64")
    endif()
elseif(WIN32)
    set(ADDON_DEST "${CMAKE_CURRENT_SOURCE_DIR}/../plugin/win/x64")
endif()

add_custom_command(TARGET metronome-addon POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${ADDON_DEST}"
    COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:metronome-addon>" "${ADDON_DEST}/"
    COMMENT "Copying metronome-addon.uxpaddon to ${ADDON_DEST}"
)
