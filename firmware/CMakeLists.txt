cmake_minimum_required(VERSION 3.13)

# Copia pico_sdk_import.cmake da $PICO_SDK_PATH/external/ in questa cartella
include(pico_sdk_import.cmake)

project(retro_pad_hub C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

add_executable(retro_pad_hub
    src/main.c
    src/snes.c
    src/joybus.c
    src/psx.c
    src/usb_descriptors.c
    src/leds.c
)

pico_generate_pio_header(retro_pad_hub ${CMAKE_CURRENT_LIST_DIR}/src/joybus.pio)
pico_generate_pio_header(retro_pad_hub ${CMAKE_CURRENT_LIST_DIR}/src/ws2812.pio)

target_include_directories(retro_pad_hub PRIVATE src)

target_link_libraries(retro_pad_hub
    pico_stdlib
    hardware_pio
    hardware_clocks
    tinyusb_device
    tinyusb_board
)

pico_add_extra_outputs(retro_pad_hub)   # genera il .uf2
