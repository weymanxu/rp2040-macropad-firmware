#include "debouncer.hpp"

Debouncer::Debouncer(uint8_t num_keys, uint32_t debounce_us, Mode mode)
    : num_keys_(num_keys > kMaxKeys ? kMaxKeys : num_keys),
      debounce_us_(debounce_us),
      mode_(mode),
      mask_(num_keys_ >= 32 ? 0xFFFFFFFFu : ((1u << num_keys_) - 1u)) {}

uint32_t Debouncer::update(uint32_t raw, uint32_t now_us) {
    raw &= mask_;
    const uint32_t flipped = raw ^ last_raw_;

    for (uint8_t k = 0; k < num_keys_; ++k) {
        const uint32_t bit = 1u << k;

        // Any flip restarts that key's "has it been steady?" timer.
        if (flipped & bit) {
            last_change_us_[k] = now_us;
        }

        const bool raw_down = raw & bit;
        const bool stable_down = stable_ & bit;
        if (raw_down == stable_down) {
            continue;  // nothing to decide for this key
        }

        const bool steady = (now_us - last_change_us_[k]) >= debounce_us_;

        if (mode_ == Mode::EagerPress && raw_down) {
            stable_ |= bit;  // eager: accept the press right away
        } else if (steady) {
            stable_ ^= bit;  // raw has held its new value long enough: accept it
        }
    }

    last_raw_ = raw;
    return stable_;
}
