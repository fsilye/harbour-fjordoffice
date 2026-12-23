# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only
#
# The app. The engine comes ready-made in payload/ (tools/make-payload.sh), so that the
# Sailfish SDK builds only this.

cmake_minimum_required(VERSION 3.5)
project(harbour-fjordoffice CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

# Passed by the RPM spec (-DAPP_VERSION=%{version})
set(APP_VERSION "dev" CACHE STRING "Application version shown in the app")

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/payload/lib/libfjordengine.so")
    message(FATAL_ERROR "payload/ is missing: make it with tools/make-payload.sh, or let GitHub Actions build")
endif()

find_package(Qt5 COMPONENTS Core DBus Gui Network Qml Quick LinguistTools REQUIRED)
include(FindPkgConfig)
pkg_search_module(SAILFISH sailfishapp REQUIRED)

add_executable(harbour-fjordoffice
    src/main.cpp
    src/core/Commands.cpp
    src/core/CompoundFile.cpp
    src/core/DocumentInfo.cpp
    src/core/OpenError.cpp
    src/core/PageLayout.cpp
    src/core/PageLinks.cpp
    src/core/RecentFiles.cpp
    src/core/SheetLayout.cpp
    src/core/Recovery.cpp
    src/core/TextSelection.cpp
    src/engine/Converter.cpp
    src/engine/DocumentController.cpp
    src/engine/EngineLibrary.cpp
    src/engine/EngineWorker.cpp
    src/platform/FileOpener.cpp
    src/view/DocumentView.cpp
    src/view/PreviewImages.cpp
    src/view/SelectionView.cpp
    src/view/FieldFrames.cpp
    src/core/DavXml.cpp
    src/core/ServerUrl.cpp
    src/nextcloud/NextcloudAccount.cpp
    src/nextcloud/NextcloudClient.cpp
    src/nextcloud/NextcloudFiles.cpp
    src/nextcloud/NextcloudSync.cpp
    src/view/DocumentInput.cpp
    src/view/SheetHeadings.cpp
    src/view/SheetView.cpp
)
target_include_directories(harbour-fjordoffice PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/engine
    ${SAILFISH_INCLUDE_DIRS}
)
target_compile_definitions(harbour-fjordoffice PRIVATE
    APP_VERSION="${APP_VERSION}"
    QT_NO_CAST_FROM_ASCII
)
# Harbour asks for it, since the RPM has libraries of its own; the app loads them by their full
# path anyway. An RPATH, not a RUNPATH: the validator looks for that
set_target_properties(harbour-fjordoffice PROPERTIES
    BUILD_WITH_INSTALL_RPATH TRUE
    INSTALL_RPATH "/usr/share/harbour-fjordoffice/lib")
target_link_options(harbour-fjordoffice PRIVATE "LINKER:--disable-new-dtags")
target_link_libraries(harbour-fjordoffice Qt5::DBus Qt5::Gui Qt5::Network Qt5::Qml Qt5::Quick ${SAILFISH_LDFLAGS} dl)

# Translations: translations/harbour-fjordoffice-<lang>.ts -> .qm
file(GLOB TsFiles "translations/*.ts")
qt5_add_translation(QmFiles ${TsFiles})
add_custom_target(translations ALL DEPENDS ${QmFiles})

install(TARGETS harbour-fjordoffice RUNTIME DESTINATION bin)
install(DIRECTORY qml payload/lib payload/runtime payload/samples payload/licenses
        DESTINATION share/harbour-fjordoffice)
install(FILES ${QmFiles} DESTINATION share/harbour-fjordoffice/translations)
install(FILES harbour-fjordoffice.desktop DESTINATION share/applications)
foreach(size 86x86 108x108 128x128 172x172)
    install(FILES icons/${size}/harbour-fjordoffice.png DESTINATION share/icons/hicolor/${size}/apps)
endforeach()
