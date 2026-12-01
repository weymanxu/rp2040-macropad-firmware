// console.hpp — the text commands you can send over the USB serial port.
//
// The macropad shows up as two things at once: a keyboard and a serial port. You (or
// tools/macropad.py) type commands like "set 0 0x03 0x10" into the serial port to
// remap keys without reflashing. Every reply ends with a line that is either "OK" or
// "ERR <reason>", so a program always knows when the reply is finished.
//
// Pure logic: no Pico SDK headers, so it compiles and runs in the laptop tests.
#pragma once

#include <cstddef>
#include <cstdint>

#include "settings.hpp"
#include "stats.hpp"

constexpr const char* kFirmwareVersion = "1.0.0";

// Commands that need hardware (flash, rebooting) are handed back to main.cpp.
enum class ConsoleAction {
    None,        // response is already in `out`
    Save,        // caller writes settings to flash, then prints OK / ERR
    ResetStats,  // caller clears the measurements, then prints OK
    Bootloader,  // caller prints OK, then reboots into the USB bootloader
};

struct ConsoleContext {
    Settings& settings;        // live settings; commands change these directly
    const Settings& defaults;  // what "defaults" restores
    uint8_t num_keys;
    const ScanStats& scan_stats;
    const LatencyTracker& latency;
};

// Runs one command line. `line` gets modified (split into words). The reply is
// written to `out`, always NUL-terminated. For any action except None, `out` is
// left empty and the caller finishes the job.
ConsoleAction handle_command(char* line, ConsoleContext& ctx, char* out, size_t out_len);
