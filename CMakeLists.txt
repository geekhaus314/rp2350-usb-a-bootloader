cmake_minimum_required(VERSION 3.13)

set(PICO_PLATFORM rp2350)
set(PICO_BOARD waveshare_rp2350_usb_a)

include(pico_sdk_import.cmake)

project(rp2350_usb_a_fw C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

pico_sdk_init()

add_subdirectory(bootloader)
add_subdirectory(gridos)
add_subdirectory(app)

find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(APP_UF2_OFFSET "${CMAKE_BINARY_DIR}/app/rp2350_app_store.uf2")
set(COMBINED_UF2 "${CMAKE_BINARY_DIR}/rp2350_combined.uf2")

add_custom_command(
    OUTPUT "${APP_UF2_OFFSET}"
    COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/scripts/offset_uf2.py"
            "${CMAKE_BINARY_DIR}/app/rp2350_app.uf2"
            "${APP_UF2_OFFSET}"
            0x10000
    DEPENDS rp2350_app "${CMAKE_SOURCE_DIR}/scripts/offset_uf2.py"
    COMMENT "Shifting app UF2 to flash storage 0x10010000"
    VERBATIM
)

add_custom_command(
    OUTPUT "${COMBINED_UF2}"
    COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/scripts/merge_uf2.py"
            "${COMBINED_UF2}"
            "${CMAKE_BINARY_DIR}/bootloader/rp2350_bootloader.uf2"
            "${APP_UF2_OFFSET}"
    COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/scripts/check_uf2_layout.py"
            --boot "${CMAKE_BINARY_DIR}/bootloader/rp2350_bootloader.uf2"
            --app "${APP_UF2_OFFSET}"
            --combined "${COMBINED_UF2}"
    DEPENDS rp2350_bootloader "${APP_UF2_OFFSET}"
            "${CMAKE_SOURCE_DIR}/scripts/merge_uf2.py"
            "${CMAKE_SOURCE_DIR}/scripts/check_uf2_layout.py"
    COMMENT "Merging bootloader and app UF2s -> rp2350_combined.uf2"
    VERBATIM
)

add_custom_target(combined_uf2 ALL
    DEPENDS "${COMBINED_UF2}"
)
