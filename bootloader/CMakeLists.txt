add_executable(rp2350_bootloader
    main.cpp
)

pico_enable_stdio_usb(rp2350_bootloader 1)
pico_enable_stdio_uart(rp2350_bootloader 0)

target_link_libraries(rp2350_bootloader
    pico_stdlib
    pico_bootrom
    hardware_clocks
)

pico_override_flash_size(rp2350_bootloader 65536)
pico_add_extra_outputs(rp2350_bootloader)
