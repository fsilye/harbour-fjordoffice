# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only
#
# The engine (editors-engine, with x2t in the process) and the engine test around it:
#   cmake -S engine-test -B build -DEDITORS_ENGINE_DIR=... -DCORE_SOURCE_DIR=... -DCORE_LIBS_DIR=...

cmake_minimum_required(VERSION 3.22)
project(engine_test CXX)

set(EDITORS_ENGINE_DIR "" CACHE PATH "editors-engine checkout, with our patch")
set(ENGINE_TEST_VERSION "dev" CACHE STRING "Version shown in the log")

add_subdirectory("${EDITORS_ENGINE_DIR}" editors-engine)
target_compile_definitions(eoengine PRIVATE EO_X2T_IN_PROCESS)
target_sources(eoengine PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/x2t_in_process.cpp")
target_link_libraries(eoengine PRIVATE "${CORE_LIBS_DIR}/libx2tlib.so")

add_library(enginetest SHARED engine_test.cpp)
target_compile_features(enginetest PRIVATE cxx_std_17)
target_compile_definitions(enginetest PRIVATE LINUX _LINUX ENGINE_TEST_VERSION="${ENGINE_TEST_VERSION}")
target_include_directories(enginetest PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/app/src" PRIVATE "${CORE_SOURCE_DIR}")
target_link_libraries(enginetest PRIVATE eoengine
    "${CORE_LIBS_DIR}/libdoctrenderer.so" "${CORE_LIBS_DIR}/libgraphics.so" "${CORE_LIBS_DIR}/libkernel.so")

add_executable(engine-test cli.cpp)
target_link_libraries(engine-test PRIVATE enginetest)

set_target_properties(eoengine enginetest engine-test PROPERTIES
    BUILD_RPATH "\$ORIGIN;${CORE_LIBS_DIR}" INSTALL_RPATH "\$ORIGIN")
