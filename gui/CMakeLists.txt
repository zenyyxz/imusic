cmake_minimum_required(VERSION 3.16)
project(imusic-gui VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.2 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2)
find_package(Threads REQUIRED)

qt_standard_project_setup(REQUIRES 6.2)

# Embed the imusic core library directly into the GUI binary
if(NOT TARGET imusic_core)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/.. ${CMAKE_CURRENT_BINARY_DIR}/imusic_core_build)
endif()

qt_add_executable(imusic-gui
    src/main.cpp
    src/app_controller.cpp
    src/app_controller.hpp
)

qt_add_qml_module(imusic-gui
    URI IMusicGui
    VERSION 1.0
    QML_FILES
        qml/Main.qml
)

qt_add_resources(imusic-gui "app_assets"
    PREFIX "/"
    FILES
        assets/icon.svg
)

target_include_directories(imusic-gui PRIVATE src)

target_link_libraries(imusic-gui PRIVATE
    imusic_core
    Threads::Threads
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
)

target_compile_options(imusic-gui PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

install(TARGETS imusic-gui RUNTIME DESTINATION bin)
