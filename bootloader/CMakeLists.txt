add_executable(rp2350_bootloader
    main.cpp
)

pico_set_linker_script(rp2350_bootloader
    ${CMAKE_CURRENT_SOURCE_DIR}/memmap_bootloader.ld
)

pico_enable_stdio_usb(rp2350_bootloader 1)
pico_enable_stdio_uart(rp2350_bootloader 0)

target_link_libraries(rp2350_bootloader
    pico_stdlib
    pico_bootrom
    hardware_clocks
)

pico_add_extra_outputs(rp2350_bootloader)
