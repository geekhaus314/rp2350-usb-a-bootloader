add_library(gridos STATIC
    src/sched_policy.cpp
    src/cli_parse.cpp
    src/fan_policy.cpp
    src/kernel.cpp
    src/board.cpp
    src/cli.cpp
    src/context_switch.S
)

target_include_directories(gridos PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

pico_generate_pio_header(gridos ${CMAKE_CURRENT_SOURCE_DIR}/src/ws2812.pio)

target_link_libraries(gridos PUBLIC
    pico_stdlib
    pico_multicore
    hardware_pio
    hardware_dma
    hardware_pwm
    hardware_adc
    hardware_clocks
    hardware_irq
    hardware_sync
    hardware_exception
    hardware_timer
    hardware_watchdog
    pico_bootrom
)

target_compile_options(gridos PRIVATE -O2)
