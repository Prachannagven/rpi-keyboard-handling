cmake_minimum_required(VERSION 3.13)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)
project(blinky C CXX ASM)

pico_sdk_init()

add_executable(blinky
	main.c
)

target_link_libraries(blinky
	pico_stdlib
)

pico_add_extra_outputs(blinky)
