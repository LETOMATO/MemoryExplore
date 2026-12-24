.PHONY: build build-ninja clean

BUILD_DIR ?= build
CMAKE_BUILD_TYPE ?= Release

build:
	cmake -S . -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=$(CMAKE_BUILD_TYPE)
	cmake --build $(BUILD_DIR) --parallel

build-ninja:
	cmake -S . -B build-ninja -G Ninja -DCMAKE_BUILD_TYPE=$(CMAKE_BUILD_TYPE)
	cmake --build build-ninja --parallel

clean:
	cmake -E remove_directory $(BUILD_DIR)
