// debouncer.hpp — turns noisy raw switch readings into clean pressed/released states.
//
// When a mechanical switch closes, the contacts bounce for a few milliseconds, so one
// press can read as pressed/released/pressed/... on consecutive scans. The debouncer
// only lets a change through once it's believable.
//
// Pure logic: no Pico SDK headers, so it compiles and runs in the laptop tests.
#pragma once

#include <cstdint>

// Keys are stored as bits in a uint32_t (bit 0 = key 0), so at most 32 keys.
constexpr uint8_t kMaxKeys = 32;

class Debouncer {
public:
    enum class Mode : uint8_t {
        // A change (press or release) only counts after the raw reading has stayed
        // the same for the whole debounce time. Very noise-proof, but every press
        // arrives at least one debounce time late.
        Deferred = 0,
        // A press counts the moment it's seen; a release still has to be steady for
        // the debounce time. Much lower press latency, slightly more sensitive to
        // electrical noise.
        EagerPress = 1,
    };

    Debouncer(uint8_t num_keys, uint32_t debounce_us, Mode mode);

    // Feed one raw scan (bit set = switch closed) taken at time now_us.
    // Returns the debounced state. now_us can come from any free-running
    // microsecond counter; wraparound is fine because we only subtract times.
    uint32_t update(uint32_t raw, uint32_t now_us);

    uint32_t state() const { return stable_; }

    void set_debounce_us(uint32_t us) { debounce_us_ = us; }
    uint32_t debounce_us() const { return debounce_us_; }
    void set_mode(Mode mode) { mode_ = mode; }
    Mode mode() const { return mode_; }

private:
    uint8_t num_keys_;
    uint32_t debounce_us_;
    Mode mode_;
    uint32_t mask_;                           // one bit per key that exists
    uint32_t stable_ = 0;                     // debounced state we report
    uint32_t last_raw_ = 0;                   // raw state from the previous scan
    uint32_t last_change_us_[kMaxKeys] = {};  // when each key's raw reading last flipped
};
