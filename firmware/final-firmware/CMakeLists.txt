cmake_minimum_required(VERSION 3.13)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(pico_sdk_import.cmake)
project(pico_keyboard_events C CXX ASM)
pico_sdk_init()

# Making sure PICO_PIO_USB_PATH is defined
if(NOT PICO_PIO_USB_PATH)
  if(DEFINED ENV{PICO_PIO_USB_PATH})
    set(PICO_PIO_USB_PATH "$ENV{PICO_PIO_USB_PATH}")
  else()
    message(FATAL_ERROR "Set PICO_PIO_USB_PATH to your Pico-PIO-USB checkout")
  endif()
endif()

# Making sure PICO_PIO_USB_PATH/CMakeLists.txt exists
if(NOT EXISTS "${PICO_PIO_USB_PATH}/CMakeLists.txt")
  message(FATAL_ERROR "Pico-PIO-USB not found at ${PICO_PIO_USB_PATH}")
endif()

add_subdirectory("${PICO_PIO_USB_PATH}" pico_pio_usb)

add_executable(pico_keyboard_events
  src/main.c 
  src/key_events.c 
  src/keyboard_bridge.c 
  src/usb_host.c 
  src/usb_descriptors.c
  ${PICO_TINYUSB_PATH}/src/portable/raspberrypi/pio_usb/hcd_pio_usb.c
)

target_include_directories(pico_keyboard_events PRIVATE src)
target_compile_definitions(pico_keyboard_events PRIVATE PIO_USB_USE_TINYUSB=1)
target_compile_options(pico_keyboard_events PRIVATE -Wall -Wextra)

target_link_libraries(pico_keyboard_events PRIVATE
  pico_stdlib 
  pico_multicore 
  pico_util 
  pico_pio_usb 
  tinyusb_host 
  tinyusb_device)

pico_add_extra_outputs(pico_keyboard_events)
