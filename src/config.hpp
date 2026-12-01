// config.hpp — everything specific to YOUR board lives here.
//
// Before the first build, open your QMK keyboard folder and copy over:
//   - "matrix_pins" -> kRowPins / kColPins
//   - "diode_direction" -> kDiodeDirection
//   - your keymap (keymap.c) -> kDefaultKeymap
// Then change MACROPAD_PINS_CHECKED to 1. The build refuses to compile until you do,
// because scanning the wrong pins just gives you a board that silently does nothing.
#pragma once

#include <cstdint>

#include "hid_report.hpp"
#include "debouncer.hpp"

#ifndef MACROPAD_PINS_CHECKED
#define MACROPAD_PINS_CHECKED 1  // <-- set to 1 once the pins below match your PCB
#endif

namespace cfg {

// ---------------------------------------------------------------------------
// Matrix wiring (matches RP2040-Macropad-V0.kicad_sch)
// ---------------------------------------------------------------------------
constexpr uint8_t kRows = 2;
constexpr uint8_t kCols = 3;
constexpr uint8_t kRowPins[kRows] = {2, 3};     // ROW0 = GPIO2, ROW1 = GPIO3 (from schematic)
constexpr uint8_t kColPins[kCols] = {4, 5, 6};  // COL0-2 = GPIO4-6 (from schematic)

// Which way the diodes point, same meaning as QMK's "diode_direction".
//   Col2Row: the firmware drives one ROW low at a time and reads the columns.
//   Row2Col: the firmware drives one COLUMN low at a time and reads the rows.
enum class DiodeDirection { Col2Row, Row2Col };
constexpr DiodeDirection kDiodeDirection = DiodeDirection::Row2Col;  // diode bars face the columns

constexpr uint8_t kNumKeys = kRows * kCols;  // key index = row * kCols + col

// ---------------------------------------------------------------------------
// Default keymap — used until you save a different one from the remap tool.
// Once you've saved a keymap, the saved one wins (reflashing doesn't erase it), so
// after editing this run `python tools/macropad.py defaults --save` to switch back.
// Each entry is {modifiers, HID key code}. 1-6 are easy to see in any text box,
// which makes them a good first test. Common codes:
//   0x04-0x1D = A-Z, 0x1E-0x27 = 1-9,0, 0x3A-0x45 = F1-F12, 0x68-0x73 = F13-F24
// Modifiers: kModCtrl, kModShift, kModAlt, kModGui (see hid_report.hpp)
// ---------------------------------------------------------------------------
constexpr KeyAction kDefaultKeymap[kNumKeys] = {
    {0, 0x1E}, {0, 0x1F}, {0, 0x20},  // row 0: 1 2 3
    {0, 0x21}, {0, 0x22}, {0, 0x23},  // row 1: 4 5 6
};

// ---------------------------------------------------------------------------
// Debouncing defaults (can be changed live from the console)
// ---------------------------------------------------------------------------
constexpr uint32_t kDefaultDebounceUs = 5000;  // 5 ms, same default as QMK
constexpr Debouncer::Mode kDefaultDebounceMode = Debouncer::Mode::Deferred;

// ---------------------------------------------------------------------------
// Safety net: hold these two keys while plugging the board in to jump straight
// to the RP2040's USB bootloader (the RPI-RP2 drive), no BOOT button needed.
// ---------------------------------------------------------------------------
constexpr uint8_t kBootKeyA = 0;             // top-left
constexpr uint8_t kBootKeyB = kNumKeys - 1;  // bottom-right

// ---------------------------------------------------------------------------
// Matrix timing
// ---------------------------------------------------------------------------
// After driving a line low, wait this long before reading so the signal settles.
constexpr uint32_t kSelectSettleUs = 1;
// After releasing a line, wait (at most this long) for every input to read high
// again before the next line is driven. Skipping this causes "ghost" presses.
constexpr uint32_t kUnselectTimeoutUs = 20;

}  // namespace cfg

static_assert(MACROPAD_PINS_CHECKED,
              "Copy your real matrix pins and diode direction from your QMK keyboard.json "
              "into src/config.hpp, then set MACROPAD_PINS_CHECKED to 1.");
static_assert(cfg::kNumKeys <= kMaxKeys, "Too many keys for a 32-bit key mask");
