cmake_minimum_required(VERSION 3.22)

project(JCam VERSION 1.0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

include(GNUInstallDirs)

find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets Multimedia)

qt_standard_project_setup(REQUIRES 6.8)

# ---------------------------------------------------------------------------
# Core library: camera backend + UI, shared by the app and the test suite.
# ---------------------------------------------------------------------------
add_library(jcam_core STATIC
    src/camera/CameraBackend.h
    src/camera/QtCameraBackend.h
    src/camera/QtCameraBackend.cpp
    src/ui/CameraItemDelegate.h
    src/ui/CameraItemDelegate.cpp
    src/ui/MainWindow.h
    src/ui/MainWindow.cpp
    src/ui/PreviewWidget.h
    src/ui/PreviewWidget.cpp
    src/ui/Theme.h
    src/ui/Theme.cpp
)

target_include_directories(jcam_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(jcam_core PUBLIC Qt6::Widgets Qt6::Multimedia)
target_compile_definitions(jcam_core PUBLIC JCAM_VERSION="${PROJECT_VERSION}")

if(MSVC)
    target_compile_options(jcam_core PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(jcam_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ---------------------------------------------------------------------------
# Application
# ---------------------------------------------------------------------------
qt_add_executable(JCam
    WIN32
    MACOSX_BUNDLE
    src/main.cpp
    resources/jcam.qrc
)

target_link_libraries(JCam PRIVATE jcam_core)

if(UNIX AND NOT APPLE)
    # Conventional lowercase executable name on Linux (and inside Flatpak).
    set_target_properties(JCam PROPERTIES OUTPUT_NAME "jcam")
endif()

if(WIN32)
    target_sources(JCam PRIVATE resources/win/jcam.rc)
    target_include_directories(JCam PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/resources/win")
    set_source_files_properties(resources/win/jcam.rc PROPERTIES
        OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/resources/win/jcam.ico")
endif()

if(APPLE)
    set(JCAM_BUNDLE_VERSION "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}.${PROJECT_VERSION_PATCH}")
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/macos/Info.plist.in"
        "${CMAKE_CURRENT_BINARY_DIR}/Info.plist"
        @ONLY
    )
    target_sources(JCam PRIVATE resources/macos/jcam.icns)
    set_source_files_properties(resources/macos/jcam.icns PROPERTIES
        MACOSX_PACKAGE_LOCATION "Resources")
    set_target_properties(JCam PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_BINARY_DIR}/Info.plist"
        MACOSX_BUNDLE_BUNDLE_NAME "JCam"
        MACOSX_BUNDLE_GUI_IDENTIFIER "dev.jcam.JCam"
        MACOSX_BUNDLE_BUNDLE_VERSION "${JCAM_BUNDLE_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${JCAM_BUNDLE_VERSION}"
        MACOSX_BUNDLE_ICON_FILE "jcam.icns"
    )
endif()

install(TARGETS JCam
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    BUNDLE DESTINATION .
)

if(UNIX AND NOT APPLE)
    # Desktop-entry / icon names for regular Linux installs and .deb packages.
    install(FILES packaging/linux/jcam.desktop DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
    install(FILES resources/icons/jcam.png
        DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps"
        RENAME jcam.png)
    # Flatpak requires the desktop file, AppStream metadata and icon to be named
    # after the application ID (dev.jcam.JCam).
    install(FILES packaging/flatpak/dev.jcam.JCam.desktop DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
    install(FILES packaging/flatpak/dev.jcam.JCam.metainfo.xml DESTINATION "${CMAKE_INSTALL_DATADIR}/metainfo")
    install(FILES resources/icons/jcam.png
        DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps"
        RENAME dev.jcam.JCam.png)
endif()

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
