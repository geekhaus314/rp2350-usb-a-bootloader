cmake_minimum_required(VERSION 3.13)

set(PICO_PLATFORM rp2350)
set(PICO_BOARD pico2)

include(pico_sdk_import.cmake)

project(rp2350_usb_a_fw C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

pico_sdk_init()

# Shared hardware definitions for Waveshare RP2350-USB-A
add_compile_definitions(
    PICO_FLASH_SIZE_BYTES=2097152
)

add_subdirectory(bootloader)
add_subdirectory(app)

# Automatically merge bootloader + app into a single UF2
find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(COMBINED_UF2 "${CMAKE_BINARY_DIR}/rp2350_combined.uf2")

add_custom_command(
    OUTPUT "${COMBINED_UF2}"
    COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/scripts/merge_uf2.py"
            "${COMBINED_UF2}"
            "${CMAKE_BINARY_DIR}/bootloader/rp2350_bootloader.uf2"
            "${CMAKE_BINARY_DIR}/app/rp2350_app.uf2"
    DEPENDS rp2350_bootloader rp2350_app "${CMAKE_SOURCE_DIR}/scripts/merge_uf2.py"
    COMMENT "Merging bootloader and app UF2s -> rp2350_combined.uf2"
    VERBATIM
)

add_custom_target(combined_uf2 ALL
    DEPENDS "${COMBINED_UF2}"
)
