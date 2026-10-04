.PHONY: all build clean

all: build

build:
	cmake -S . -B build -DPICO_BOARD=pico
	cmake --build build
clean:
	cmake --build build --target clean

