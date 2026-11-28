# Copyright (C) 2026 Lucas Ho
# SPDX-License-Identifier: AGPL-3.0-or-later
#
# Static, lightweight (KissFFT, Eigen only) Essentia for Windows, built with
# Visual Studio's clang-cl toolset (MSVC ABI, CRT and STL).
#
# Why clang-cl and not cl.exe: roguevector.h's OS_WIN32 branch calls
# std::vector internals (_Myfirst()/_Mylast()/_Myend()) that the MSVC STL
# removed, so cl.exe cannot compile Essentia unmodified. Under clang-cl the
# header's __clang__ branch is used instead; tests/beat_smoke.cpp checks that
# it holds for the MSVC STL. The addon is built with the same toolset (-T
# ClangCL) so both sides see the same RogueVector.
#
# Essentia's own waf build cannot target MSVC (its win32 branch hardcodes
# MinGW), so this file compiles the *unmodified* pinned Essentia sources with
# the same file list, algorithm registry and defines as the macOS waf build
# (--build-static --lightweight= --fft=KISS). Those inputs are captured from the
# macOS build by scripts/gen-essentia-msvc-inputs.sh into this folder.
#
#   cmake -S essentia-msvc -B build-essentia -A x64 -T ClangCL -DESSENTIA_SRC=<essentia checkout> \
#         -DEigen3_DIR=<eigen>/share/eigen3/cmake
#   cmake --build build-essentia --config Release
#   cmake --install build-essentia --config Release --prefix third_party/essentia-install

cmake_minimum_required(VERSION 3.20)
project(essentia-msvc C CXX)

set(ESSENTIA_SRC "" CACHE PATH "Essentia source checkout at the pinned commit")
if(NOT EXISTS "${ESSENTIA_SRC}/src/essentia/essentia.h")
    message(FATAL_ERROR "ESSENTIA_SRC=${ESSENTIA_SRC} is not an Essentia checkout")
endif()

# Same standard as the macOS waf build (-std=c++14).
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Match the addon's default dynamic CRT (/MD) so they link together.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")

find_package(Eigen3 REQUIRED NO_MODULE)

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/sources.txt" _rel_sources)
set(_sources "${CMAKE_CURRENT_SOURCE_DIR}/essentia_algorithms_reg.cpp")
foreach(rel IN LISTS _rel_sources)
    list(APPEND _sources "${ESSENTIA_SRC}/${rel}")
endforeach()

add_library(essentia STATIC ${_sources})

# Include paths from src/wscript (ctx.env.INCLUDES), plus this folder for the
# generated version.h.
set(_S "${ESSENTIA_SRC}/src")
target_include_directories(essentia PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${_S}"
    "${_S}/essentia"
    "${_S}/essentia/scheduler"
    "${_S}/essentia/streaming"
    "${_S}/essentia/streaming/algorithms"
    "${_S}/essentia/utils"
    "${_S}/3rdparty"
    "${_S}/3rdparty/spline"
    "${_S}/3rdparty/nnls"
    "${_S}/3rdparty/kiss_fft130"
    "${_S}/3rdparty/cephes/bessel"
)

# Defines from the macOS waf configure (build/c4che/_cache.py DEFINES), plus
# what MSVC needs for the POSIX math constants and to keep <windows.h> from
# defining min/max macros.
target_compile_definitions(essentia PRIVATE
    GTEST_HAS_TR1_TUPLE=0
    HAVE_EIGEN3=1
    EIGEN_PERMANENTLY_DISABLE_STUPID_WARNINGS
    EIGEN_MPL2_ONLY
    __STDC_CONSTANT_MACROS
    _USE_MATH_DEFINES
    NOMINMAX
    _CRT_SECURE_NO_WARNINGS
    # config.h marks every class __declspec(dllexport) on Windows. This is a
    # static library, so there is nothing to export, and under clang-cl the
    # attribute forces early instantiation of EssentiaFactory<>::_instance,
    # which breaks the explicit specializations in essentia.cpp. Turn
    # __declspec(dllexport) into an empty __declspec() for Essentia only (the
    # addon keeps it for its UXP entry point).
    dllexport=
)
target_link_libraries(essentia PRIVATE Eigen3::Eigen)

if(MSVC)
    # /bigobj: Eigen-heavy translation units exceed the default section count.
    # /utf-8: sources contain UTF-8 in comments and strings.
    target_compile_options(essentia PRIVATE /EHsc /bigobj /utf-8 /W1)
endif()
if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    message(FATAL_ERROR "Build with the ClangCL toolset (-T ClangCL); cl.exe cannot "
                        "compile Essentia's roguevector.h unmodified.")
endif()

# Install layout identical to `waf install`: lib/ + include/essentia/**.h
install(TARGETS essentia ARCHIVE DESTINATION lib)
install(DIRECTORY "${_S}/essentia/" DESTINATION include/essentia
        FILES_MATCHING PATTERN "*.h")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/version.h" DESTINATION include/essentia)
