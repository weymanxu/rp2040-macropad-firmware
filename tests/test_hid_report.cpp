// Tests for building the USB keyboard report.
#include "check.hpp"
#include "hid_report.hpp"

namespace {
const KeyAction kSix[6] = {
    {0, 0x04},              // A
    {0, 0x05},              // B
    {kModCtrl, 0x06},       // Ctrl+C
    {0, 0xE1},              // Left Shift (as a key code)
    {kModCtrl | kModShift, 0x10},  // Ctrl+Shift+M
    {0, 0x00},              // unassigned
};
}  // namespace

TEST(nothing_pressed_is_empty_report) {
    const KeyboardReport r = build_report(0, kSix, 6);
    CHECK(r == KeyboardReport{});
}

TEST(plain_key) {
    const KeyboardReport r = build_report(0b000001, kSix, 6);
    CHECK_EQ(r.mods, 0);
    CHECK_EQ(r.codes[0], 0x04);
    CHECK_EQ(r.codes[1], 0);
}

TEST(key_with_modifier) {
    const KeyboardReport r = build_report(0b000100, kSix, 6);
    CHECK_EQ(r.mods, kModCtrl);
    CHECK_EQ(r.codes[0], 0x06);
}

TEST(modifier_keycode_goes_into_modifier_byte) {
    const KeyboardReport r = build_report(0b001000, kSix, 6);
    CHECK_EQ(r.mods, kModShift);  // 0xE1 = Left Shift = bit 1
    CHECK_EQ(r.codes[0], 0);
}

TEST(several_keys_combine) {
    const KeyboardReport r = build_report(0b011011, kSix, 6);  // A, B, Shift, Ctrl+Shift+M
    CHECK_EQ(r.mods, kModCtrl | kModShift);
    CHECK_EQ(r.codes[0], 0x04);
    CHECK_EQ(r.codes[1], 0x05);
    CHECK_EQ(r.codes[2], 0x10);
    CHECK_EQ(r.codes[3], 0);
}

TEST(unassigned_key_does_nothing) {
    const KeyboardReport r = build_report(0b100000, kSix, 6);
    CHECK(r == KeyboardReport{});
}

TEST(duplicate_codes_listed_once) {
    const KeyAction same[2] = {{0, 0x04}, {0, 0x04}};
    const KeyboardReport r = build_report(0b11, same, 2);
    CHECK_EQ(r.codes[0], 0x04);
    CHECK_EQ(r.codes[1], 0);
}

TEST(more_than_six_keys_reports_rollover_error) {
    KeyAction many[8];
    for (int i = 0; i < 8; ++i) many[i] = {kModAlt, static_cast<uint8_t>(0x04 + i)};
    const KeyboardReport r = build_report(0xFF, many, 8);
    CHECK_EQ(r.mods, kModAlt);
    for (int i = 0; i < 6; ++i) CHECK_EQ(r.codes[i], kErrorRollOver);
}

TEST(report_comparison) {
    KeyboardReport a, b;
    CHECK(a == b);
    b.codes[5] = 1;
    CHECK(a != b);
}
