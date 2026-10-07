.PHONY: all build clean read_flash

all: build

build:
	cmake -S . -B build -DPICO_BOARD=pico
	cmake --build build
	mv ./build/compile_commands.json .
clean:
	cmake --build build --target clean

flash:
	cp ./build/pico_keyboard_events.uf2 /run/media/pranav/RPI-RP2/

read_flash:
	@set -eu; \
	mkdir -p ../../experiments; \
	dump="../../experiments/flash-log-$$(date +%Y-%m-%d_%H-%M-%S).bin"; \
	sudo picotool save -r 0x10180000 0x10200000 -t bin "$$dump"; \
	sudo chown "$$(id -u):$$(id -g)" "$$dump"; \
	python3 ../../tools/decode_flash_log.py "$$dump"

clean_flash:
	sudo picotool erase -r 0x10180000 0x10200000
