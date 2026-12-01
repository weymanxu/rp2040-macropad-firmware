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
cmake_minimum_required(VERSION 3.13)

# --- Board settings -----------------------------------------------------------
# "pico" assumes a 12 MHz crystal and a 2 MB W25Q-series flash chip, like the
# Raspberry Pi Pico. If your PCB uses something different:
#   - a different flash size: change PICO_FLASH_SIZE_BYTES below
#   - a non-Winbond flash chip that won't boot: uncomment the boot2_generic_03h line
set(PICO_BOARD pico CACHE STRING "Board type")
# set(PICO_DEFAULT_BOOT_STAGE2 boot2_generic_03h)

include(pico_sdk_import.cmake)

project(macropad_firmware C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

# --- The firmware -------------------------------------------------------------
set(APP_SOURCES
    src/main.cpp
    src/matrix.cpp
    src/debouncer.cpp
    src/hid_report.cpp
    src/settings.cpp
    src/stats.cpp
    src/console.cpp
    src/storage.cpp
    src/usb_descriptors.c
)

add_executable(macropad ${APP_SOURCES})

# src/ has to be on the include path so TinyUSB finds our tusb_config.h.
target_include_directories(macropad PRIVATE ${CMAKE_CURRENT_LIST_DIR}/src)

# Uncomment if your flash chip isn't 2 MB (value in bytes):
# target_compile_definitions(macropad PRIVATE PICO_FLASH_SIZE_BYTES=4194304)

# Warnings on for our own files only (not the whole SDK).
set_source_files_properties(${APP_SOURCES} PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra")

target_link_libraries(macropad PRIVATE
    pico_stdlib      # GPIO, timers, sleep
    pico_bootrom     # reset_usb_boot()
    pico_flash       # flash_safe_execute()
    hardware_flash   # flash erase / program
    pico_unique_id   # USB serial number
    tinyusb_device   # the USB stack
)

# We run our own USB serial port, so turn off the SDK's printf-over-USB/UART
# (the UART version would also grab GPIO 0/1, which your matrix might use).
pico_enable_stdio_usb(macropad 0)
pico_enable_stdio_uart(macropad 0)

pico_set_program_name(macropad "RP2040 Macropad")
pico_set_program_version(macropad "1.0.0")

# Produces macropad.uf2 (the file you drag onto the RPI-RP2 drive), plus .bin/.hex/.elf.
pico_add_extra_outputs(macropad)
