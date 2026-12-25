add_executable(rp2350_app
    main.cpp
)

pico_set_linker_script(rp2350_app
    ${CMAKE_CURRENT_SOURCE_DIR}/memmap_app.ld
)

pico_enable_stdio_usb(rp2350_app 1)
pico_enable_stdio_uart(rp2350_app 0)

target_link_libraries(rp2350_app
    pico_stdlib
    pico_multicore
    hardware_pio
    hardware_clocks
)

pico_add_extra_outputs(rp2350_app)
