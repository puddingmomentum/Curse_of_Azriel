cmake_minimum_required(VERSION 3.20)
project(curse_of_azriel VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK3 REQUIRED IMPORTED_TARGET gtk+-3.0)

add_executable(curse_of_azriel
    src/main.cpp
    src/assets.cpp
    src/game.cpp
    src/renderer.cpp
)

target_compile_options(curse_of_azriel PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(curse_of_azriel PRIVATE PkgConfig::GTK3)
