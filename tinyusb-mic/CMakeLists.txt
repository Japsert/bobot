# CMakeLists.txt for tinyusb-mic (Raspberry Pi Pico)
# Editor-agnostic: works from the command line and with Zed + clangd.
# Comments by Claude

cmake_minimum_required(VERSION 3.13)

# Language standards, and export compile_commands.json
# so clangd can index the project
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Target board (override with -DPICO_BOARD=pico2 / pico_w / ...)
set(PICO_BOARD pico CACHE STRING "Board type")

# Pull in the Pico SDK; located via the PICO_SDK_PATH environment variable.
# Must come before project().
include(pico_sdk_import.cmake)

project(tinyusb-mic C CXX ASM)

# Initialize the Pico SDK
pico_sdk_init()

# Define the executable and its sources
add_executable(tinyusb-mic
    tinyusb-mic.c
    usb_descriptors.c
    usb.c
    led.c
    dma.c
    pio.c
)

# Program metadata embedded in the binary (visible to picotool info)
pico_set_program_name(tinyusb-mic "tinyusb-mic")
pico_set_program_version(tinyusb-mic "0.1")

# Stdio routing: UART enabled, USB CDC disabled
pico_enable_stdio_uart(tinyusb-mic 1)
pico_enable_stdio_usb(tinyusb-mic 0)

# Compile the PIO program into a header in the build directory
pico_generate_pio_header(tinyusb-mic ${CMAKE_CURRENT_LIST_DIR}/tinyusb-mic.pio)

# Link against the SDK libraries this project uses
target_link_libraries(tinyusb-mic
    pico_stdlib
    hardware_pio
    hardware_dma
    tinyusb_device
    tinyusb_board
)

# Make headers in the project root visible to the compiler
target_include_directories(tinyusb-mic PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}
    ${PICO_SDK_PATH}/lib/tinyusb/src
)

# Generate .uf2, .bin, .hex and .map alongside the .elf
pico_add_extra_outputs(tinyusb-mic)
