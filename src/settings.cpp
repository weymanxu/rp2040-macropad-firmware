#include "settings.hpp"

namespace {

constexpr uint32_t kMagic = 0x4441504Du;  // "MPAD" when read as little-endian bytes
constexpr uint16_t kVersion = 1;

constexpr size_t kOffMagic = 0;
constexpr size_t kOffVersion = 4;
constexpr size_t kOffCount = 6;
constexpr size_t kOffKeys = 8;
constexpr size_t kOffDebounce = kOffKeys + 2 * kMaxKeys;  // 72
constexpr size_t kOffMode = kOffDebounce + 4;             // 76
constexpr size_t kOffCrc = 80;
static_assert(kOffCrc + 4 == kSettingsBlobSize, "layout and size disagree");

void put_u16(uint8_t* p, uint16_t v) {
    p[0] = static_cast<uint8_t>(v);
    p[1] = static_cast<uint8_t>(v >> 8);
}
void put_u32(uint8_t* p, uint32_t v) {
    for (int i = 0; i < 4; ++i) p[i] = static_cast<uint8_t>(v >> (8 * i));
}
uint16_t get_u16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
uint32_t get_u32(const uint8_t* p) {
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= static_cast<uint32_t>(p[i]) << (8 * i);
    return v;
}

}  // namespace

uint32_t crc32(const uint8_t* data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 1u) ? (crc >> 1) ^ 0xEDB88320u : (crc >> 1);
        }
    }
    return ~crc;
}

size_t encode_settings(const Settings& s, uint8_t* out, size_t out_len) {
    if (out_len < kSettingsBlobSize) return 0;

    for (size_t i = 0; i < kSettingsBlobSize; ++i) out[i] = 0;
    put_u32(out + kOffMagic, kMagic);
    put_u16(out + kOffVersion, kVersion);
    put_u16(out + kOffCount, kMaxKeys);
    for (size_t k = 0; k < kMaxKeys; ++k) {
        out[kOffKeys + 2 * k] = s.keys[k].mods;
        out[kOffKeys + 2 * k + 1] = s.keys[k].code;
    }
    put_u32(out + kOffDebounce, s.debounce_us);
    out[kOffMode] = static_cast<uint8_t>(s.debounce_mode);
    put_u32(out + kOffCrc, crc32(out, kOffCrc));
    return kSettingsBlobSize;
}

bool decode_settings(const uint8_t* data, size_t len, Settings& out) {
    if (data == nullptr || len < kSettingsBlobSize) return false;
    if (get_u32(data + kOffMagic) != kMagic) return false;
    if (get_u16(data + kOffVersion) != kVersion) return false;
    if (get_u16(data + kOffCount) != kMaxKeys) return false;
    if (get_u32(data + kOffCrc) != crc32(data, kOffCrc)) return false;

    const uint32_t debounce = get_u32(data + kOffDebounce);
    const uint8_t mode = data[kOffMode];
    if (debounce > kMaxDebounceUs) return false;
    if (mode > static_cast<uint8_t>(Debouncer::Mode::EagerPress)) return false;

    Settings s;
    for (size_t k = 0; k < kMaxKeys; ++k) {
        s.keys[k].mods = data[kOffKeys + 2 * k];
        s.keys[k].code = data[kOffKeys + 2 * k + 1];
    }
    s.debounce_us = debounce;
    s.debounce_mode = static_cast<Debouncer::Mode>(mode);
    out = s;
    return true;
}
