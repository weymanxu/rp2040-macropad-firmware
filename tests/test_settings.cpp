// Tests for packing settings into bytes for flash, and rejecting bad data.
#include <cstring>

#include "check.hpp"
#include "settings.hpp"

namespace {
Settings sample() {
    Settings s;
    s.keys[0] = {kModCtrl | kModShift, 0x10};
    s.keys[5] = {0, 0x68};
    s.keys[31] = {0x80, 0xE7};
    s.debounce_us = 1234;
    s.debounce_mode = Debouncer::Mode::EagerPress;
    return s;
}
}  // namespace

TEST(crc32_known_value) {
    const char* text = "123456789";
    CHECK_EQ(crc32(reinterpret_cast<const uint8_t*>(text), 9), 0xCBF43926u);
}

TEST(round_trip) {
    uint8_t blob[kSettingsBlobSize];
    CHECK_EQ(encode_settings(sample(), blob, sizeof(blob)), kSettingsBlobSize);

    Settings out;
    CHECK(decode_settings(blob, sizeof(blob), out));
    for (int k = 0; k < kMaxKeys; ++k) CHECK(out.keys[k] == sample().keys[k]);
    CHECK_EQ(out.debounce_us, 1234);
    CHECK(out.debounce_mode == Debouncer::Mode::EagerPress);
}

TEST(blank_flash_is_rejected) {
    uint8_t blank[kSettingsBlobSize];
    std::memset(blank, 0xFF, sizeof(blank));  // what erased flash reads as
    Settings out;
    out.debounce_us = 777;
    CHECK(!decode_settings(blank, sizeof(blank), out));
    CHECK_EQ(out.debounce_us, 777);  // left untouched
}

TEST(any_flipped_bit_is_rejected) {
    uint8_t blob[kSettingsBlobSize];
    encode_settings(sample(), blob, sizeof(blob));
    for (size_t byte = 0; byte < kSettingsBlobSize; ++byte) {
        blob[byte] ^= 0x10;
        Settings out;
        CHECK(!decode_settings(blob, sizeof(blob), out));
        blob[byte] ^= 0x10;
    }
}

TEST(too_short_is_rejected) {
    uint8_t blob[kSettingsBlobSize];
    encode_settings(sample(), blob, sizeof(blob));
    Settings out;
    CHECK(!decode_settings(blob, kSettingsBlobSize - 1, out));
    CHECK(!decode_settings(nullptr, kSettingsBlobSize, out));
}

TEST(encode_needs_room) {
    uint8_t small[10];
    CHECK_EQ(encode_settings(sample(), small, sizeof(small)), 0);
}

TEST(out_of_range_values_rejected_even_with_good_crc) {
    Settings s = sample();
    s.debounce_us = kMaxDebounceUs + 1;
    uint8_t blob[kSettingsBlobSize];
    encode_settings(s, blob, sizeof(blob));
    Settings out;
    CHECK(!decode_settings(blob, sizeof(blob), out));
}
