# CMakeLists.txt for usb-mic (Raspberry Pi Pico)
# Editor-agnostic: works from the command line and with Zed + clangd.
# Comments by Claude

cmake_minimum_required(VERSION 3.13)

# Language standards, and export compile_commands.json so clangd can index the project
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Target board (override with -DPICO_BOARD=pico2 / pico_w / ...)
set(PICO_BOARD pico CACHE STRING "Board type")

# Pull in the Pico SDK; located via the PICO_SDK_PATH environment variable.
# Must come before project().
include(pico_sdk_import.cmake)

project(usb-mic C CXX ASM)

# Initialize the Pico SDK
pico_sdk_init()

# Define the executable and its sources
add_executable(usb-mic usb-mic.c)

# Program metadata embedded in the binary (visible to picotool info)
pico_set_program_name(usb-mic "usb-mic")
pico_set_program_version(usb-mic "0.1")

# Stdio routing: UART disabled, USB CDC enabled
pico_enable_stdio_uart(usb-mic 0)
pico_enable_stdio_usb(usb-mic 1)

# Compile the PIO program into a C header (usb-mic.pio.h) in the build directory
pico_generate_pio_header(usb-mic ${CMAKE_CURRENT_LIST_DIR}/usb-mic.pio)

# Link against the SDK libraries this project uses
target_link_libraries(usb-mic
    pico_stdlib
    hardware_pio
    hardware_dma
)

# Make headers in the project root visible to the compiler
target_include_directories(usb-mic PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}
)

# Generate .uf2, .bin, .hex and .map alongside the .elf
pico_add_extra_outputs(usb-mic)
