# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Initialise pico_sdk from installed location
# (note this can come from environment, CMake cache etc)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.3.1)
set(toolchainVersion 15_2_Rel1)
set(picotoolVersion 2.3.1)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(usb-mic C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# Add executable. Default name is the project name, version 0.1

add_executable(usb-mic usb-mic.c )

pico_set_program_name(usb-mic "usb-mic")
pico_set_program_version(usb-mic "0.1")

# Modify the below lines to enable/disable output over UART/USB
pico_enable_stdio_uart(usb-mic 0)
pico_enable_stdio_usb(usb-mic 1)


# Compile PIO program into C header
pico_generate_pio_header(usb-mic ${CMAKE_CURRENT_LIST_DIR}/usb-mic.pio)

# Add the standard library to the build
target_link_libraries(usb-mic
        pico_stdlib
        hardware_pio
        hardware_dma
)

# Add the standard include files to the build
target_include_directories(usb-mic PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}
)

# Generate uf2 in addition to .elf
pico_add_extra_outputs(usb-mic)
