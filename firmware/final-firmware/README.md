# Pico keyboard passthrough firmware

This is the main RP2040 firmware. A physical keyboard is attached to a PIO USB
host on GP10/GP11. The Pico presents itself to the laptop as a native USB HID
keyboard, with an additional CDC serial interface for connection messages.
Core 0 owns the complete passthrough. Core 1 receives observations and records
them in a reserved flash area; no predictor is implemented yet.

## Architecture and ownership

```text
Physical keyboard
  -> GP10/GP11 PIO USB -> TinyUSB host (root-hub port 1)
  -> Core 0 HID report callback
       |-> bounded report ring -> native USB HID device -> laptop keyboard input
       |-> press/release/status events -> queue_t -> Core 1 flash log
  -> native USB CDC device (root-hub port 0) -> laptop status terminal
```

**Core 0** calls both `tuh_task()` and `tud_task()`. TinyUSB host callbacks run
when `tuh_task()` handles a host event; device callbacks run when `tud_task()`
handles a device event. Both callback families therefore run on Core 0. Core 0
also owns the previous keyboard report, the outgoing report ring, and CDC
output. It never waits for Core 1 to accept an observation.

**Core 1** consumes the Pico SDK `queue_t`, retains the latest 256 presses in
RAM, and appends events to the reserved flash log. It does not touch
either USB stack or the outgoing keyboard reports. The two cores do not share
a mutable predictor table.

### Why complete HID reports are forwarded

A boot-keyboard input report contains one modifier byte, one reserved byte,
and six keycode slots. The report represents which keys are **currently held**.
For example, holding Left Shift and A sets the Shift modifier bit and places
HID usage `0x04` in a keycode slot. Pressing Ctrl+Arrow sends Ctrl's modifier
bit together with the arrow's HID usage. Releasing a key removes it from the
next report. The laptop's keyboard driver interprets these reports according
to its configured layout and shortcuts; the firmware does not convert them
to ASCII.

Core 0 forwards the complete report whenever it changes. Separately, it
compares the new report with the previous one to create analysis events. A
held key present in consecutive reports does not create repeated press
events; a disappearance creates a release event. Modifier-bit changes become
events with HID usages `0xE0` through `0xE7`. The analysis events do **not**
control the passthrough, so dropping an analysis event cannot block USB.

### Trace of one A-key press

1. The keyboard sends USB signaling on D+/D- to GP10/GP11 after the PIO host
   polls its HID interrupt endpoint. Pico-PIO-USB handles the electrical USB
   signaling. TinyUSB's PIO host controller and HID host layer deliver the
   resulting input report to the application.
2. The Core 0 main loop calls `usb_host_task()`, which calls `tuh_task()`.
   TinyUSB invokes `tuh_hid_report_received_cb()` for the selected keyboard.
   For an unshifted A press, the report contains keycode `0x04` in one of its
   six key slots; the modifier byte is zero.
3. The callback checks that this is an eight-byte boot-keyboard report. If it
   differs from `previous`, it calls `keyboard_bridge_receive()`. That function
   copies the **whole** report into the Core 0 outgoing ring and saves it as
   `current` for HID GET_REPORT requests.
4. The callback calls `publish_differences()`. Its `was_down()` checks show
   that `0x04` was absent from the previous report, so `key_events_publish()`
   tries to put a `KEY_EVENT_PRESSED` observation into the inter-core queue.
   The callback then copies the new report to `previous` and calls
   `tuh_hid_receive_report()` to request another keyboard report. It never
   waits for the queue or the laptop.
5. Back in Core 0's main loop, `tud_task()` services the native USB device.
   `keyboard_bridge_task()` checks `tud_hid_ready()` and calls
   `tud_hid_keyboard_report()` with the report's modifier byte and six key
   slots. TinyUSB sends that HID state over the Pico's Micro-USB connection.
   The laptop's keyboard driver interprets `0x04` as the A key; its configured
   keyboard layout determines which character an application receives.
6. Independently, `analysis_core1_main()` removes the event from `queue_t`,
   retains the press in RAM, and stages an eight-byte flash record. A full
   page or one second of inactivity causes a flash write. No predictor is run
   yet. If the keyboard
   repeats the same held-key report, the callback sees no state change, so it
   queues no additional observation or laptop-bound report.
7. When A is released, the keyboard reports an empty key slot. The same host
   callback queues the new complete state for the laptop and publishes a
   `KEY_EVENT_RELEASED` observation for Core 1. The laptop sees the key-up.

For Shift+A, the report carries the Left Shift modifier bit **and** keycode
`0x04`; the native USB HID report preserves both. For Ctrl+Arrow, it preserves
Ctrl's modifier bit and the arrow keycode in the same way. If both change in
one physical report, the current analysis code publishes non-modifier key
transitions before modifier transitions; the laptop receives their combined
state in one complete report.

## Files and responsibilities

| File | What it contains |
| --- | --- |
| `CMakeLists.txt` | Defines the Pico target, source files, TinyUSB host/device support, Pico-PIO-USB library, and UF2 output. It includes TinyUSB's PIO host controller source. |
| `pico_sdk_import.cmake` | Reads `PICO_SDK_PATH` and imports the Pico SDK CMake setup. |
| `Makefile` | Small convenience wrapper around CMake `build` and `clean` commands. |
| `src/tusb_config.h` | Enables the TinyUSB PIO host, native device, CDC, and HID classes; sets endpoint and host buffer sizes. |
| `src/usb_descriptors.c` | Describes the laptop-facing composite USB device: one CDC interface pair plus one boot-keyboard HID interface. |
| `src/main.c` | Sets the 120 MHz clock, initializes the inter-core queue and flash lockout, launches Core 1, initializes both USB stacks, and services passthrough and CDC status. |
| `src/usb_host.h`, `src/usb_host.c` | Configure PIO USB on GP10/GP11, handle keyboard enumeration and input reports, compare reports for observation events, and handle physical disconnects. |
| `src/keyboard_bridge.h`, `src/keyboard_bridge.c` | Buffer complete reports for the laptop-facing HID endpoint, send them when TinyUSB is ready, and answer device HID callbacks. |
| `src/key_events.h`, `src/key_events.c` | Define press, release, connect, and disconnect events and the nonblocking Core 0 to Core 1 `queue_t`. |
| `src/key_history.h`, `src/key_history.c` | Core 1's 256-press RAM ring for later experiments; this ring is not persistent. |
| `src/flash_log.h`, `src/flash_log.c` | Core 1's append-only flash recorder, page scan, and safe flash writes. |
| `../../tools/decode_flash_log.py` | Converts a raw `picotool` flash dump into matching CSV and readable TXT files. |

### Entry points and application functions

| Function | Core | Role |
| --- | --- | --- |
| `main()` | 0 | Starts the system and repeatedly calls `usb_host_task()`, `tud_task()`, and `keyboard_bridge_task()`. |
| `analysis_core1_main()` | 1 | Consumes events, updates RAM history, and stages records for flash. |
| `usb_host_init()` | 0 | Configures PIO USB with D+ on GP10 and initializes TinyUSB host port 1. |
| `usb_host_task()` | 0 | Calls `tuh_task()`; host callbacks run during this call. |
| `usb_host_keyboard_connected()` / `usb_host_take_status_change()` | 0 | Let the main loop emit connection messages over CDC. |
| `keyboard_bridge_receive()` | 0 | Copies a new complete keyboard report into the outgoing ring. |
| `keyboard_bridge_disconnect()` | 0 | Queues an empty report so the laptop releases held keys. |
| `keyboard_bridge_task()` | 0 | Sends the next report with `tud_hid_keyboard_report()` when the native USB HID endpoint is ready. |
| `key_events_init()` | 0, before Core 1 launch | Allocates a 64-event Pico SDK queue. |
| `key_events_publish()` | 0 | Attempts a nonblocking enqueue and increments a dropped-event counter if full. |
| `key_events_wait()` | 1 | Blocks until the next analysis event is available. |
| `key_events_try_get()` / `key_events_take_dropped()` | Available helpers | Nonblocking dequeue and atomic retrieval of the queue-overflow count; neither is currently used by the observation loop. |

`flash_log_init()` scans existing pages at startup. `flash_log_record()` stages
an eight-byte record; `flash_log_flush_if_due()` writes a 256-byte page after
one second of inactivity. `flash_safe_execute()` temporarily locks out Core 0
while Core 1 programs a page. That brief pause can affect USB timing, so the
hardware behavior must be checked during typing.

`was_down()` and `publish_differences()` in `usb_host.c` are private helpers.
They compare the current and previous reports and publish transitions. The
`enqueue()` helper in `keyboard_bridge.c` manages the separate Core 0 report
ring; that ring is **not** the inter-core queue.

### TinyUSB callbacks

| Callback | Trigger and behavior |
| --- | --- |
| `tuh_hid_mount_cb()` | A keyboard HID interface appears on the PIO host. Selects the first keyboard interface, clears prior state, publishes a connected event, and requests a report. |
| `tuh_hid_report_received_cb()` | A keyboard report arrives. Accepts an eight-byte boot report, forwards a changed report, emits press/release observations, saves it as the previous report, and requests the next report. |
| `tuh_hid_umount_cb()` | The selected keyboard disappears. Emits releases and a disconnected event, and queues an empty laptop-facing report. |
| `tud_mount_cb()` | The laptop configures the Pico's USB device. Drops old buffered reports and starts from the keyboard's current state. |
| `tud_umount_cb()` | The laptop disconnects the Pico's USB device. Clears buffered outgoing reports. |
| `tud_hid_get_report_cb()` | The laptop asks for the current input report; returns the latest keyboard state. |
| `tud_hid_set_report_cb()` | The laptop sends an output report, usually keyboard LED state. It is currently ignored. |
| `tud_descriptor_device_cb()`, `tud_descriptor_configuration_cb()`, `tud_descriptor_string_cb()`, `tud_hid_descriptor_report_cb()` | Supply descriptors when the laptop enumerates the native USB device. |

The PIO host is TinyUSB root-hub **port 1**. The native USB HID/CDC device is
root-hub **port 0**. The native USB pins are part of the Pico's Micro-USB
connector and are separate from GP10/GP11.

## Hardware wiring

| Keyboard connection | Pico connection |
| --- | --- |
| USB D+ | GP10 through a roughly 22–27 Ω series resistor |
| USB D- | GP11 through a roughly 22–27 Ω series resistor |
| USB GND | Pico GND |
| USB VBUS | Pico VBUS/5 V for an initial low-power keyboard test |

Power the Pico through its native Micro-USB port from the laptop. The default
Pico-PIO-USB configuration uses PIO0 state machines 0, 1, and 2 and requires
adjacent data pins with D- immediately above D+ here. `main()` selects
120 MHz, a multiple of 12 MHz needed for PIO USB bit timing. The PIO side is
the USB **host**; the native USB peripheral is a USB **device**.

## Build, flash, and test

From this directory, with the SDK and Pico-PIO-USB checkouts installed:

```sh
export PICO_SDK_PATH=/path/to/pico-sdk
export PICO_PIO_USB_PATH=/path/to/Pico-PIO-USB
cmake -S . -B build -DPICO_BOARD=pico
cmake --build build -j4
```

The output is `build/pico_keyboard_events.uf2`. Hold BOOTSEL while connecting
the Pico's Micro-USB port, then copy the UF2 to the `RPI-RP2` drive. After it
reboots, the laptop should detect a keyboard and a CDC serial device such as
`/dev/ttyACM0`. Open the CDC port to see `Keyboard connected` or
`Keyboard disconnected`; keystrokes are delivered as HID keyboard input, so
they appear in the laptop application that has keyboard focus, not in CDC.

For a hardware check, use a text editor and try A, Shift+A, a shifted digit,
Enter, an arrow, Ctrl+Arrow, and holding then releasing a key. Keep another
keyboard available during testing. A successful build checks compilation and
linking only; this USB path still needs validation on a physical Pico and
keyboard.

## Persistent flash log and BOOTSEL extraction

This implementation targets the **original Raspberry Pi Pico with 2 MiB of
flash**. CMake limits the firmware image to the first 1.5 MiB. The final
512 KiB, flash offset `0x180000` to `0x1FFFFF` (XIP addresses `0x10180000` to
`0x101FFFFF`), holds log data. No extra hardware or wiring is required beyond
the existing keyboard setup. **Do not use this image on a different flash
layout without updating both the linker reservation and log offsets.**

Core 1 stages at most 30 events in RAM, then programs one 256-byte page. It
also writes a partial page after one second without new events and immediately
after a keyboard disconnect. Each page has a 16-byte header, checksum, and up
to 30 eight-byte records. A record contains milliseconds since boot, HID code,
modifier byte, event kind, and a marker. The capacity is **61,440 events**;
press and release usually use two records per physical key. On reboot the
firmware scans used pages and continues at the first erased page. It never
erases during capture and stops at full capacity. CDC prints `Flash log full;
recording stopped` if a terminal is connected. This log is append-only.

To extract it on Linux:

1. Stop typing and wait at least **two seconds** so the RAM page is committed.
2. Unplug the Pico's Micro-USB cable. Hold **BOOTSEL** while reconnecting it.
   `RPI-RP2` appears. The keyboard passthrough stops in BOOTSEL mode.
3. From `firmware/final-firmware`, run:

   ```sh
   make read_flash
   ```

The Make target saves a timestamped dump at read time in the repository's
`experiments/` directory, then creates matching `.csv` and `.txt` files there.
For example, `flash-log-2026-10-05_14-30-00.bin` produces
`flash-log-2026-10-05_14-30-00.csv` and `.txt`. It uses `sudo` for `picotool`
because this setup needs elevated USB access, then returns ownership of the
dump to your user. The CSV contains `page,slot,pico_ms,event,hid,modifiers`. The
TXT approximates typed text using a US keyboard layout; shortcuts are shown
as tags because their effect depends on the laptop application. Press and
release events are distinct, and modifier usages `0xE0` through `0xE7` are
included. `pico_ms` restarts at zero on each boot; page numbers retain capture
order across boots. Keep the `.bin` backup until you are happy with the CSV.

When you have backed up the data and want a fresh log, **explicitly erase only
the reserved data range** while still in BOOTSEL mode:

```sh
picotool erase -r 0x10180000 0x10200000
```

Do not use `picotool erase -a`: that erases the firmware too. Reconnect without
BOOTSEL to run the firmware again. Copying a new UF2 normally programs the
firmware area and does not erase this reserved range; avoid whole-chip erase
tools if you want to retain the log. The `RPI-RP2` volume itself does not show
`flash-log.csv` because it is a BOOTSEL programming interface, not a writable
general-purpose filesystem.

The `Makefile` provides `make` (configure and build) and `make clean` (remove
compiled outputs from an existing build). For direct CMake use, `-S` selects
this source directory, `-B` selects generated build files, and `-DPICO_BOARD=pico`
selects the original RP2040 Pico. `build/` is generated and ignored by Git.

## Current limits and failure behavior

- The selected physical interface must provide the standard eight-byte
  **boot-keyboard report**. One keyboard interface is handled at a time. The
  format supports six simultaneous non-modifier keys and eight modifier bits.
- Separate consumer/media keys, mouse interfaces, NKRO or report-ID-only
  formats, and keyboard LED output reports are not forwarded. Supporting an
  arbitrary keyboard requires interpreting its HID report descriptor and
  exposing suitable device-side HID reports.
- The 32-report outgoing ring never blocks host processing. If it fills, it
  discards older pending reports and keeps the newest complete state, so a
  short intermediate press can be lost under saturation. On physical keyboard
  disconnect, an empty report releases keys at the laptop.
- The 64-event inter-core queue is also nonblocking for Core 0. Overflow drops
  observations and increments an atomic counter; the current Core 1 loop does
  not display that counter. Flash writes briefly stop Core 0 and may affect
  keyboard passthrough timing. This needs hardware validation.
- Events still in the 30-record RAM page can be lost if power is removed before
  the one-second flush. An unexpected power loss during page programming may
  leave one invalid page; the decoder warns and skips that page. Once full,
  new events are discarded until you explicitly erase the log.
- CDC connection messages represent the latest connection state. Opening the
  status terminal after several transitions does not replay each old message.

The next development stage can add counters or predictors to Core 1 by
consuming `key_event_t` observations. Passthrough stays on Core 0.
