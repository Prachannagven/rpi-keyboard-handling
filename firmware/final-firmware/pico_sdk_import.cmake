# Standard Pico SDK import, with PICO_SDK_PATH supplied through CMake or the environment.
if(NOT PICO_SDK_PATH)
  set(PICO_SDK_PATH "$ENV{PICO_SDK_PATH}")
endif()
if(NOT PICO_SDK_PATH)
  message(FATAL_ERROR "Set PICO_SDK_PATH to your pico-sdk checkout")
endif()
include("${PICO_SDK_PATH}/external/pico_sdk_import.cmake")
