# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only

cmake_minimum_required(VERSION 3.5)
project(harbour-enginetest CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

find_package(Qt5 COMPONENTS Core Gui Qml Quick REQUIRED)
include(FindPkgConfig)
pkg_search_module(SAILFISH sailfishapp REQUIRED)

add_executable(harbour-enginetest src/main.cpp src/EngineTest.cpp)
target_include_directories(harbour-enginetest PRIVATE ${SAILFISH_INCLUDE_DIRS})
target_compile_options(harbour-enginetest PRIVATE ${SAILFISH_CFLAGS_OTHER})
target_link_libraries(harbour-enginetest Qt5::Core Qt5::Gui Qt5::Qml Qt5::Quick ${SAILFISH_LDFLAGS} dl)

install(TARGETS harbour-enginetest RUNTIME DESTINATION bin)
install(DIRECTORY qml DESTINATION share/harbour-enginetest)
install(DIRECTORY payload/ DESTINATION share/harbour-enginetest)
install(FILES harbour-enginetest.desktop DESTINATION share/applications)
foreach(size 86x86 108x108 128x128 172x172)
    install(FILES icons/${size}/harbour-enginetest.png DESTINATION share/icons/hicolor/${size}/apps)
endforeach()
