# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only
#
# Tests of the app's own code without its Silica pages, on Linux with Qt 5 and the real engine:
#   cmake -S tests -B build/tests -DPAYLOAD_DIR=... && cmake --build build/tests && ctest --test-dir build/tests

cmake_minimum_required(VERSION 3.16)
project(fjordoffice_tests CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(PAYLOAD_DIR "" CACHE PATH "The app's collected files (tools/make-payload.sh)")

find_package(Qt5 REQUIRED COMPONENTS Core DBus Gui Network Quick Test)
enable_testing()

set(APP "${CMAKE_CURRENT_SOURCE_DIR}/..")
add_library(app STATIC
    ${APP}/src/core/Commands.cpp
    ${APP}/src/core/CompoundFile.cpp
    ${APP}/src/core/DocumentInfo.cpp
    ${APP}/src/core/OpenError.cpp
    ${APP}/src/core/PageLayout.cpp
    ${APP}/src/core/PageLinks.cpp
    ${APP}/src/core/RecentFiles.cpp ${APP}/src/core/RecentFiles.h
    ${APP}/src/core/SheetLayout.cpp
    ${APP}/src/core/Recovery.cpp
    ${APP}/src/core/TextSelection.cpp
    ${APP}/src/engine/Converter.cpp
    ${APP}/src/engine/DocumentController.cpp ${APP}/src/engine/DocumentController.h
    ${APP}/src/engine/EngineLibrary.cpp
    ${APP}/src/engine/EngineWorker.cpp ${APP}/src/engine/EngineWorker.h
    ${APP}/src/platform/FileOpener.cpp ${APP}/src/platform/FileOpener.h
    ${APP}/src/view/DocumentView.cpp ${APP}/src/view/DocumentView.h
    ${APP}/src/view/PreviewImages.cpp
    ${APP}/src/view/SelectionView.cpp ${APP}/src/view/SelectionView.h
    ${APP}/src/view/FieldFrames.cpp ${APP}/src/view/FieldFrames.h
    ${APP}/src/core/DavXml.cpp
    ${APP}/src/core/ServerUrl.cpp
    ${APP}/src/nextcloud/NextcloudAccount.cpp ${APP}/src/nextcloud/NextcloudAccount.h
    ${APP}/src/nextcloud/NextcloudClient.cpp ${APP}/src/nextcloud/NextcloudClient.h
    ${APP}/src/nextcloud/NextcloudFiles.cpp ${APP}/src/nextcloud/NextcloudFiles.h
    ${APP}/src/nextcloud/NextcloudSync.cpp ${APP}/src/nextcloud/NextcloudSync.h
    ${APP}/src/view/DocumentInput.cpp ${APP}/src/view/DocumentInput.h
    ${APP}/src/view/SheetHeadings.cpp ${APP}/src/view/SheetHeadings.h
    ${APP}/src/view/SheetView.cpp ${APP}/src/view/SheetView.h
)
target_include_directories(app PUBLIC ${APP}/src ${APP}/engine)
target_compile_definitions(app PUBLIC QT_NO_CAST_FROM_ASCII)
target_compile_options(app PUBLIC -Wall -Wextra)
target_link_libraries(app PUBLIC Qt5::Core Qt5::DBus Qt5::Gui Qt5::Network Qt5::Quick ${CMAKE_DL_LIBS})

# The app's program in its other role
add_executable(converter converter.cpp)
target_link_libraries(converter app)
target_compile_definitions(converter PRIVATE PAYLOAD_DIR="${PAYLOAD_DIR}")

foreach(test commands documentinfo pagelayout pagelinks textselection sheetlayout recentfiles fileopener nextcloud document documentview sheetview slides badfiles)
    add_executable(tst_${test} tst_${test}.cpp)
    target_link_libraries(tst_${test} app Qt5::Test)
    target_compile_definitions(tst_${test} PRIVATE
        PAYLOAD_DIR="${PAYLOAD_DIR}" SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}" CONVERTER="$<TARGET_FILE:converter>")
    add_dependencies(tst_${test} converter)
    add_test(NAME ${test} COMMAND tst_${test})
endforeach()
