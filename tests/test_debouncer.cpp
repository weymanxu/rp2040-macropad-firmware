// Tests for the debouncer, using made-up scan timelines (times in microseconds).
#include "check.hpp"
#include "debouncer.hpp"

using Mode = Debouncer::Mode;

TEST(deferred_ignores_bounce_and_accepts_after_steady) {
    Debouncer d(6, 5000, Mode::Deferred);
    // Key 0 bounces: down, up, down, then stays down.
    CHECK_EQ(d.update(0b1, 0), 0);
    CHECK_EQ(d.update(0b0, 300), 0);
    CHECK_EQ(d.update(0b1, 700), 0);   // last flip at 700
    CHECK_EQ(d.update(0b1, 5000), 0);  // only 4300 us steady
    CHECK_EQ(d.update(0b1, 5699), 0);
    CHECK_EQ(d.update(0b1, 5700), 1);  // 5000 us steady: accepted
}

TEST(deferred_release_also_waits) {
    Debouncer d(6, 5000, Mode::Deferred);
    d.update(0b1, 0);
    CHECK_EQ(d.update(0b1, 5000), 1);
    CHECK_EQ(d.update(0b0, 10000), 1);  // released, but not steady yet
    CHECK_EQ(d.update(0b1, 10200), 1);  // bounce back
    CHECK_EQ(d.update(0b0, 10400), 1);
    CHECK_EQ(d.update(0b0, 15399), 1);
    CHECK_EQ(d.update(0b0, 15400), 0);
}

TEST(deferred_short_glitch_never_registers) {
    Debouncer d(6, 5000, Mode::Deferred);
    CHECK_EQ(d.update(0b10, 0), 0);
    CHECK_EQ(d.update(0b00, 100), 0);
    for (uint32_t t = 200; t < 20000; t += 100) {
        CHECK_EQ(d.update(0b00, t), 0);
    }
}

TEST(eager_press_is_immediate) {
    Debouncer d(6, 5000, Mode::EagerPress);
    CHECK_EQ(d.update(0b100, 1000), 0b100);
}

TEST(eager_bounce_during_press_does_not_release) {
    Debouncer d(6, 5000, Mode::EagerPress);
    d.update(0b1, 0);
    CHECK_EQ(d.update(0b0, 200), 1);
    CHECK_EQ(d.update(0b1, 400), 1);
    CHECK_EQ(d.update(0b0, 600), 1);
    CHECK_EQ(d.update(0b1, 800), 1);
}

TEST(eager_release_waits_for_steady) {
    Debouncer d(6, 5000, Mode::EagerPress);
    d.update(0b1, 0);
    CHECK_EQ(d.update(0b0, 10000), 1);
    CHECK_EQ(d.update(0b0, 14999), 1);
    CHECK_EQ(d.update(0b0, 15000), 0);
}

TEST(keys_are_independent) {
    Debouncer d(6, 5000, Mode::Deferred);
    d.update(0b000001, 0);       // key 0 down at 0
    d.update(0b100001, 3000);    // key 5 down at 3000
    CHECK_EQ(d.update(0b100001, 5000), 0b000001);  // key 0 ready, key 5 not
    CHECK_EQ(d.update(0b100001, 8000), 0b100001);  // both
}

TEST(zero_debounce_passes_raw_through) {
    Debouncer d(6, 0, Mode::Deferred);
    CHECK_EQ(d.update(0b101, 10), 0b101);
    CHECK_EQ(d.update(0b010, 20), 0b010);
}

TEST(bits_beyond_num_keys_are_ignored) {
    Debouncer d(6, 0, Mode::Deferred);
    CHECK_EQ(d.update(0xFFFFFFFFu, 10), 0b111111);
}

TEST(timer_wraparound_is_handled) {
    // The microsecond counter wraps every ~71 minutes. Subtraction still works.
    Debouncer d(6, 5000, Mode::Deferred);
    const uint32_t t0 = 0xFFFFF000u;
    d.update(0b1, t0);
    CHECK_EQ(d.update(0b1, t0 + 4999), 0);  // wraps past zero here
    CHECK_EQ(d.update(0b1, t0 + 5000), 1);
}

TEST(changing_mode_live) {
    Debouncer d(6, 5000, Mode::Deferred);
    CHECK_EQ(d.update(0b1, 0), 0);
    d.set_mode(Mode::EagerPress);
    CHECK_EQ(d.update(0b1, 100), 1);
}
