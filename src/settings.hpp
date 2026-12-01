// settings.hpp — the settings you can change at runtime, and how they're packed
// into bytes for flash (so they survive unplugging).
//
// Pure logic: no Pico SDK headers, so it compiles and runs in the laptop tests.
#pragma once

#include <cstddef>
#include <cstdint>

#include "debouncer.hpp"
#include "hid_report.hpp"

constexpr uint32_t kMaxDebounceUs = 50000;  // 50 ms; anything longer feels broken

struct Settings {
    KeyAction keys[kMaxKeys] = {};
    uint32_t debounce_us = 5000;
    Debouncer::Mode debounce_mode = Debouncer::Mode::Deferred;
};

// Stored layout (little-endian):
//   0  magic "MPAD"      4  version (u16)     6  key count (u16)
//   8  32 x {mods, code} 72 debounce_us (u32) 76 mode (u8) 77 reserved (3)
//   80 CRC-32 of bytes 0..79
constexpr size_t kSettingsBlobSize = 84;

// Returns bytes written (kSettingsBlobSize), or 0 if out is too small.
size_t encode_settings(const Settings& settings, uint8_t* out, size_t out_len);

// Returns false (and leaves out unchanged) if the data is missing, from another
// version, corrupted, or out of range — e.g. a blank flash sector full of 0xFF.
bool decode_settings(const uint8_t* data, size_t len, Settings& out);

// Standard CRC-32 (same as zip/Ethernet). crc32("123456789") == 0xCBF43926.
uint32_t crc32(const uint8_t* data, size_t len);
