// hid_report.hpp — builds the 8-byte USB keyboard report from the keys that are down.
//
// A USB keyboard doesn't send "key pressed" events. Every time something changes it
// sends the full current state: one byte of modifier bits (Ctrl, Shift, ...) plus up
// to 6 key codes. The computer works out presses and releases by comparing reports.
//
// Pure logic: no Pico SDK headers, so it compiles and runs in the laptop tests.
#pragma once

#include <cstdint>

// Modifier bits, as defined in the USB HID spec (same layout as the report's byte 0).
constexpr uint8_t kModCtrl = 0x01;
constexpr uint8_t kModShift = 0x02;
constexpr uint8_t kModAlt = 0x04;
constexpr uint8_t kModGui = 0x08;  // Windows / Command key
constexpr uint8_t kModRightCtrl = 0x10;
constexpr uint8_t kModRightShift = 0x20;
constexpr uint8_t kModRightAlt = 0x40;
constexpr uint8_t kModRightGui = 0x80;

// HID key codes 0xE0-0xE7 are the modifier keys themselves (LeftCtrl ... RightGui).
constexpr uint8_t kFirstModifierCode = 0xE0;
constexpr uint8_t kLastModifierCode = 0xE7;
// Sent in every slot when more than 6 normal keys are down ("phantom state").
constexpr uint8_t kErrorRollOver = 0x01;

// What one key does: hold these modifiers and press this key code.
// {kModCtrl | kModShift, 0x10} is Ctrl+Shift+M. code 0 = modifiers only / nothing.
struct KeyAction {
    uint8_t mods = 0;
    uint8_t code = 0;
};

inline bool operator==(const KeyAction& a, const KeyAction& b) {
    return a.mods == b.mods && a.code == b.code;
}

struct KeyboardReport {
    uint8_t mods = 0;
    uint8_t codes[6] = {0, 0, 0, 0, 0, 0};
};

bool operator==(const KeyboardReport& a, const KeyboardReport& b);
inline bool operator!=(const KeyboardReport& a, const KeyboardReport& b) { return !(a == b); }

// pressed: debounced key bits. keymap: one KeyAction per key, num_keys entries.
KeyboardReport build_report(uint32_t pressed, const KeyAction* keymap, uint8_t num_keys);
