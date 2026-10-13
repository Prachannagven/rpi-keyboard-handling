# RP2040 keyboard passthrough and prediction experiments

This repository is a Pico SDK C project for learning USB HID, RP2040 multicore
programming, and eventually next-key prediction. **Prediction is not implemented
yet.** The current main firmware passes a physical USB keyboard through a
Raspberry Pi Pico to a laptop and sends observations to the second core for
future analysis.

The Pico has two separate USB connections in this design:

```text
Physical USB keyboard                         Laptop
  D+/D- -> GP13/GP14 -> PIO USB host -> Core 0 -> native USB HID keyboard
                                       |             native USB CDC status
                                       +-> queue_t -> Core 1 observations
```

The keyboard uses Pico-PIO-USB on GPIO pins. The Pico's Micro-USB socket uses
the RP2040's native USB peripheral and remains connected to the laptop. Core 0
owns both TinyUSB stacks and forwarding; Core 1 receives key and connection
events. See the [firmware guide](firmware/final-firmware/README.md) for the
exact report flow, callback behavior, and current protocol limits.

## Repository layout

| Path | Purpose |
| --- | --- |
| `firmware/blinky/` | Independent LED-blink exercise for learning Pico SDK and CMake. It does not use USB HID. |
| `firmware/final-firmware/` | Keyboard passthrough firmware and Core 1 observation path. |
| `tools/decode_flash_log.py` | Turns a BOOTSEL flash dump into CSV and readable TXT with one command. |
| `.gitignore` | Keeps generated `build/` directories out of Git. |

Each firmware directory is its **own CMake project**. There is intentionally no
root `CMakeLists.txt`; configure and build the project you want. Source files
and CMake files are edited by hand. A `build/` directory is generated output and
can be recreated.

## Prerequisites

- Raspberry Pi Pico (RP2040), ARM embedded GCC toolchain, CMake, and the
  Raspberry Pi Pico SDK.
- Pico-PIO-USB checkout for the keyboard firmware.
- A USB keyboard and the wiring described in the
  [firmware guide](firmware/final-firmware/README.md#hardware-wiring).

Point the build at your local library checkouts. For example:

```sh
export PICO_SDK_PATH=/home/pranav/pico/pico-sdk
export PICO_PIO_USB_PATH=/home/pranav/pico/Pico-PIO-USB
```

`PICO_SDK_PATH` is used by both projects. `PICO_PIO_USB_PATH` is needed only by
the keyboard firmware. These environment variables last for the current shell
session; you can also supply them as CMake `-D` options.

## Build from the repository root

Start with blinky if you want to check the toolchain and Pico board:

```sh
cmake -S firmware/blinky -B firmware/blinky/build -DPICO_BOARD=pico
cmake --build firmware/blinky/build -j4
```

Its flashable image is `firmware/blinky/build/blinky.uf2`.

Build the keyboard firmware with:

```sh
cmake -S firmware/final-firmware -B firmware/final-firmware/build -DPICO_BOARD=pico
cmake --build firmware/final-firmware/build -j4
```

Its flashable image is
`firmware/final-firmware/build/pico_keyboard_events.uf2`. If the USB library
path is not exported, add
`-DPICO_PIO_USB_PATH=/path/to/Pico-PIO-USB` to the configure command.

`-S` names the directory containing `CMakeLists.txt`; `-B` names the generated
build directory; `-DPICO_BOARD=pico` selects the original Pico board; and `-j4`
allows four parallel build jobs. After a C source edit, repeat only the
`cmake --build ...` command. After changing a CMake file or dependency path,
rerun the corresponding `cmake -S ... -B ...` command first.

To clean compiled outputs while keeping configuration:

```sh
cmake --build firmware/final-firmware/build --target clean
```

You can also `cd` into a firmware directory and run its `make` wrapper. Its
`build` target configures and builds; its `clean` target needs an existing
configured `build/` directory.

## Flash and observe

Hold **BOOTSEL** while connecting the Pico's Micro-USB cable to the laptop.
Copy the chosen `.uf2` file to the `RPI-RP2` drive. The Pico reboots after the
copy. For the keyboard firmware, the laptop should then enumerate a keyboard
HID device and a CDC serial status port such as `/dev/ttyACM0`.

Keep another working keyboard attached while testing the passthrough. Open a
text editor to test normal keys and combinations; use the CDC port only for
connection status. Passing a build does not verify USB timing or keyboard
behavior on physical hardware.

## Planned progression

Core 1 now records HID transitions in a reserved 512 KiB flash area. See the
[flash extraction steps](firmware/final-firmware/README.md#persistent-flash-log-and-bootsel-extraction)
for BOOTSEL commands and CSV decoding. Later steps can count key
presses and add predictors there, without moving USB host or device work off
Core 0. The current firmware contains no frequency tables, predictor, or
accuracy measurement.
