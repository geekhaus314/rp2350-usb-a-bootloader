add_executable(rp2350_app
    main.cpp
)

pico_enable_stdio_usb(rp2350_app 1)
pico_enable_stdio_uart(rp2350_app 0)

target_link_libraries(rp2350_app
    gridos
    pico_stdlib
)

# Runtime window after rom_chain_image() is 1984 KiB mapped at 0x10000000.
pico_override_flash_size(rp2350_app 2031616)
pico_add_extra_outputs(rp2350_app)
