cmake_minimum_required(VERSION 3.13)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(pico_sdk_import.cmake)
project(pico_keyboard_events C CXX ASM)
# Keep the last 512 KiB of the original Pico's 2 MiB flash out of the linker image.
set(FLASH_LOG_START_OFFSET 1572864)
set(PICO_FLASH_SIZE_BYTES ${FLASH_LOG_START_OFFSET})
pico_sdk_init()
if(NOT PICO_BOARD STREQUAL "pico")
  message(FATAL_ERROR "Flash log layout is defined only for the original 2 MiB Pico")
endif()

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
  src/key_history.c
  src/flash_log.c
  src/keyboard_bridge.c 
  src/usb_host.c 
  src/usb_descriptors.c
  ${PICO_TINYUSB_PATH}/src/portable/raspberrypi/pio_usb/hcd_pio_usb.c
)

target_include_directories(pico_keyboard_events PRIVATE src)
target_compile_definitions(pico_keyboard_events PRIVATE PIO_USB_USE_TINYUSB=1 FLASH_LOG_START_OFFSET=${FLASH_LOG_START_OFFSET})
target_compile_options(pico_keyboard_events PRIVATE -Wall -Wextra)

target_link_libraries(pico_keyboard_events PRIVATE
  pico_stdlib 
  pico_multicore 
  pico_flash
  hardware_flash
  pico_util 
  pico_pio_usb 
  tinyusb_host 
  tinyusb_device)

pico_add_extra_outputs(pico_keyboard_events)
