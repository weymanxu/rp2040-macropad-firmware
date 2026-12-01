#include "matrix.hpp"

#include "config.hpp"
#include "hardware/gpio.h"
#include "pico/stdlib.h"

namespace {

using cfg::DiodeDirection;

// Col2Row: drive rows, read columns. Row2Col: drive columns, read rows.
constexpr bool kDriveRows = (cfg::kDiodeDirection == DiodeDirection::Col2Row);
constexpr uint8_t kNumStrobe = kDriveRows ? cfg::kRows : cfg::kCols;
constexpr uint8_t kNumSense = kDriveRows ? cfg::kCols : cfg::kRows;

uint8_t strobe_pin(uint8_t i) { return kDriveRows ? cfg::kRowPins[i] : cfg::kColPins[i]; }
uint8_t sense_pin(uint8_t i) { return kDriveRows ? cfg::kColPins[i] : cfg::kRowPins[i]; }

uint8_t key_index(uint8_t strobe, uint8_t sense) {
    const uint8_t row = kDriveRows ? strobe : sense;
    const uint8_t col = kDriveRows ? sense : strobe;
    return static_cast<uint8_t>(row * cfg::kCols + col);
}

uint32_t sense_mask() {
    uint32_t mask = 0;
    for (uint8_t i = 0; i < kNumSense; ++i) mask |= 1u << sense_pin(i);
    return mask;
}

// "Selecting" a strobe line = making it an output. Its output value is already 0
// (set in init), so it immediately pulls low.
void select(uint8_t pin) { gpio_set_dir(pin, GPIO_OUT); }

// "Unselecting" = back to an input with pull-up, so it floats high and can't fight
// anything. (Driving it high instead would also work, but this is safer if two
// keys short two strobe lines together.)
void unselect(uint8_t pin) { gpio_set_dir(pin, GPIO_IN); }

}  // namespace

void Matrix::init() {
    for (uint8_t i = 0; i < kNumStrobe; ++i) {
        const uint8_t pin = strobe_pin(i);
        gpio_init(pin);
        gpio_put(pin, false);  // the value it will drive when selected
        gpio_pull_up(pin);
        unselect(pin);
    }
    for (uint8_t i = 0; i < kNumSense; ++i) {
        const uint8_t pin = sense_pin(i);
        gpio_init(pin);
        gpio_set_dir(pin, GPIO_IN);
        gpio_pull_up(pin);
    }
}

uint32_t Matrix::scan() {
    static const uint32_t kSenseMask = sense_mask();
    uint32_t pressed = 0;

    for (uint8_t s = 0; s < kNumStrobe; ++s) {
        const uint8_t pin = strobe_pin(s);

        select(pin);
        busy_wait_us_32(cfg::kSelectSettleUs);
        const uint32_t levels = gpio_get_all();  // read every pin at the same instant
        unselect(pin);

        for (uint8_t i = 0; i < kNumSense; ++i) {
            const bool low = !(levels & (1u << sense_pin(i)));
            if (low) pressed |= 1u << key_index(s, i);  // low = switch closed
        }

        // The pull-ups need a moment to bring the sense lines back high. If we drove
        // the next strobe line before that, a key from THIS line could show up on
        // the next one. Wait until they're all high (or give up after a timeout).
        const uint32_t start = time_us_32();
        while ((gpio_get_all() & kSenseMask) != kSenseMask &&
               (time_us_32() - start) < cfg::kUnselectTimeoutUs) {
        }
    }
    return pressed;
}
