cmake_minimum_required(VERSION 3.16)
project(jaudio LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(ALSA REQUIRED alsa)

add_executable(jaudio src/main.c)

target_include_directories(jaudio PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_include_directories(jaudio PRIVATE ${ALSA_INCLUDE_DIRS})

target_link_libraries(jaudio PRIVATE ${ALSA_LIBRARIES})