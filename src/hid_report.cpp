#include "hid_report.hpp"

bool operator==(const KeyboardReport& a, const KeyboardReport& b) {
    if (a.mods != b.mods) return false;
    for (int i = 0; i < 6; ++i) {
        if (a.codes[i] != b.codes[i]) return false;
    }
    return true;
}

KeyboardReport build_report(uint32_t pressed, const KeyAction* keymap, uint8_t num_keys) {
    KeyboardReport report;
    int used = 0;
    bool overflow = false;

    for (uint8_t k = 0; k < num_keys; ++k) {
        if (!(pressed & (1u << k))) continue;

        const KeyAction& action = keymap[k];
        report.mods |= action.mods;

        const uint8_t code = action.code;
        if (code == 0) continue;

        if (code >= kFirstModifierCode && code <= kLastModifierCode) {
            // Modifier keys go in the modifier byte, not the 6 key slots.
            report.mods |= static_cast<uint8_t>(1u << (code - kFirstModifierCode));
            continue;
        }

        // Two keys mapped to the same code: list it once.
        bool already_listed = false;
        for (int i = 0; i < used; ++i) {
            if (report.codes[i] == code) already_listed = true;
        }
        if (already_listed) continue;

        if (used < 6) {
            report.codes[used++] = code;
        } else {
            overflow = true;
        }
    }

    if (overflow) {
        // HID spec: too many keys -> report ErrorRollOver in every slot.
        for (int i = 0; i < 6; ++i) report.codes[i] = kErrorRollOver;
    }
    return report;
}
