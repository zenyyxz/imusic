cmake_minimum_required(VERSION 3.16)
project(imusic VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)

pkg_check_modules(IMOBILEDEVICE REQUIRED IMPORTED_TARGET libimobiledevice-1.0)
pkg_check_modules(PLIST REQUIRED IMPORTED_TARGET libplist-2.0)
pkg_check_modules(TAGLIB REQUIRED IMPORTED_TARGET taglib)

# Reusable core library (shared between the CLI and the Qt6 QML GUI)
add_library(imusic_core STATIC
    src/audio_meta.cpp
    src/device.cpp
    src/music_sync.cpp
)

target_include_directories(imusic_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(imusic_core PUBLIC
    PkgConfig::IMOBILEDEVICE
    PkgConfig::PLIST
    PkgConfig::TAGLIB
)

target_compile_options(imusic_core PRIVATE
    -Wall
    -Wextra
    -Wpedantic
    -Wno-deprecated-declarations
)

# Standalone CLI executable
add_executable(imusic
    src/main.cpp
)

target_link_libraries(imusic PRIVATE imusic_core)

target_compile_options(imusic PRIVATE
    -Wall
    -Wextra
    -Wpedantic
    -Wno-deprecated-declarations
)

install(TARGETS imusic RUNTIME DESTINATION bin)
