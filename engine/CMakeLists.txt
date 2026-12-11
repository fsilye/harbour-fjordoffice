# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only
#
# What the app needs of the engine, built on Linux instead of in the Sailfish SDK: editors-engine
# with our own way to run x2t, and the small C interface that the app loads (engine_api.h). Also
# the engine test, which runs in the pipeline.
#   cmake -S engine -B build -DEDITORS_ENGINE_DIR=... -DCORE_SOURCE_DIR=... -DCORE_LIBS_DIR=...

cmake_minimum_required(VERSION 3.22)
project(fjordengine CXX)

set(EDITORS_ENGINE_DIR "" CACHE PATH "editors-engine checkout, with our patch")
set(ENGINE_TEST_VERSION "dev" CACHE STRING "Version shown in the engine test's log")

add_subdirectory("${EDITORS_ENGINE_DIR}" editors-engine)
target_compile_definitions(eoengine PRIVATE EO_X2T_IN_PROCESS)
target_sources(eoengine PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/conversion.cpp")
target_link_libraries(eoengine PRIVATE "${CORE_LIBS_DIR}/libx2tlib.so")

set(CORE_LIBRARIES "${CORE_LIBS_DIR}/libdoctrenderer.so" "${CORE_LIBS_DIR}/libgraphics.so" "${CORE_LIBS_DIR}/libkernel.so")

add_library(fjordengine SHARED engine_api.cpp runtime_folder.cpp drawing_limits.cpp)
target_compile_definitions(fjordengine PRIVATE LINUX _LINUX)
target_include_directories(fjordengine PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" PRIVATE "${CORE_SOURCE_DIR}")
target_link_libraries(fjordengine PRIVATE eoengine ${CORE_LIBRARIES} "${CORE_LIBS_DIR}/libPdfFile.so")

add_executable(engine-test ../engine-test/engine_test.cpp runtime_folder.cpp)
target_compile_definitions(engine-test PRIVATE LINUX _LINUX ENGINE_TEST_VERSION="${ENGINE_TEST_VERSION}")
target_include_directories(engine-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${CORE_SOURCE_DIR}")
target_link_libraries(engine-test PRIVATE eoengine ${CORE_LIBRARIES})

set_target_properties(eoengine fjordengine engine-test PROPERTIES
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    BUILD_RPATH "\$ORIGIN;${CORE_LIBS_DIR}" INSTALL_RPATH "\$ORIGIN")
