cmake_minimum_required(VERSION 3.21)

project(WakeOn
    VERSION 1.0.0
    DESCRIPTION "Modern cross-platform Qt/QML Wake-on-LAN manager"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS
    Core
    Gui
    Network
    Qml
    Quick
    QuickControls2
    Svg
)

find_package(Qt6 QUIET COMPONENTS Test QuickTest)

qt_standard_project_setup(REQUIRES 6.5)

# Core backend library (shared between main application and test suite)
qt_add_library(wakeon_core STATIC
    src/Device.h
    src/Device.cpp
    src/DeviceStorage.h
    src/DeviceStorage.cpp
    src/WolSender.h
    src/WolSender.cpp
    src/HostProber.h
    src/HostProber.cpp
    src/RemotePowerManager.h
    src/RemotePowerManager.cpp
    src/ArpScanner.h
    src/ArpScanner.cpp
    src/DeviceListModel.h
    src/DeviceListModel.cpp
    src/DeviceFilterModel.h
    src/DeviceFilterModel.cpp
    src/WakeController.h
    src/WakeController.cpp
)

target_include_directories(wakeon_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(wakeon_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
)

if(MSVC)
    target_compile_options(wakeon_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(wakeon_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Compiled QML UI module (shared between main executable and headless QML integration tests)
qt_add_library(wakeon_ui STATIC)

set_source_files_properties(qml/Theme.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
)

qt_add_qml_module(wakeon_ui
    URI WakeOn
    VERSION 1.0
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/WakeOn
    QML_FILES
        qml/Main.qml
        qml/Theme.qml
        qml/components/StatusBadge.qml
        qml/components/DeviceIcon.qml
        qml/components/StatCard.qml
        qml/components/DeviceCard.qml
        qml/components/DeviceDialog.qml
        qml/components/DeleteConfirmDialog.qml
        qml/components/PowerConfirmDialog.qml
        qml/components/SettingsDialog.qml
        qml/components/ToastBanner.qml
        qml/components/EmptyState.qml
    RESOURCES
        resources/icons/wakeon.svg
)

target_link_libraries(wakeon_ui PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Svg
)

# Main GUI Application
set(WAKEON_APP_SOURCES
    src/main.cpp
)
if(WIN32)
    list(APPEND WAKEON_APP_SOURCES resources/app.rc)
endif()

qt_add_executable(wakeon
    ${WAKEON_APP_SOURCES}
)

set_target_properties(wakeon PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
    OUTPUT_NAME "wakeon"
)

target_link_libraries(wakeon PRIVATE
    wakeon_core
    wakeon_uiplugin
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Svg
)

# Installation rules (Linux desktop entry & Windows deployment friendly)
include(GNUInstallDirs)
install(TARGETS wakeon
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(UNIX AND NOT APPLE)
    install(FILES resources/io.wakeon.WakeOn.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
    )
    install(FILES resources/icons/wakeon.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
    )
endif()

# Unit & QML Tests
option(WAKEON_BUILD_TESTS "Build WakeOn automated tests" ON)
if(WAKEON_BUILD_TESTS AND Qt6Test_FOUND)
    enable_testing()
    add_subdirectory(tests)
endif()
