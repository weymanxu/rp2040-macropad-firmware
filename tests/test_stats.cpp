// Tests for scan-rate and latency measurement.
#include "check.hpp"
#include "debouncer.hpp"
#include "stats.hpp"

TEST(scan_rate_over_one_second) {
    ScanStats s;
    // One scan every 10 us, each taking 4 us, for just over a second.
    for (uint32_t t = 0; t <= 1000000; t += 10) s.record_scan(t, t + 4);
    CHECK_EQ(s.scans_per_second(), 100000);
    CHECK_EQ(s.max_scan_us(), 4);
    CHECK_EQ(s.max_gap_us(), 10);
}

TEST(scan_stats_catch_a_long_gap) {
    ScanStats s;
    s.record_scan(0, 3);
    s.record_scan(10, 13);
    s.record_scan(5000, 5003);  // e.g. paused while saving to flash
    CHECK_EQ(s.max_gap_us(), 4990);
    s.reset();
    CHECK_EQ(s.max_gap_us(), 0);
}

TEST(scan_stats_reset_keeps_last_rate) {
    ScanStats s;
    for (uint32_t t = 0; t <= 1000000; t += 100) s.record_scan(t, t + 2);
    CHECK_EQ(s.scans_per_second(), 10000);
    s.reset();
    CHECK_EQ(s.scans_per_second(), 10000);  // not zeroed
    CHECK_EQ(s.max_scan_us(), 0);
}

TEST(latency_deferred_press_is_about_the_debounce_time) {
    // Simulate the real pipeline: raw -> debouncer -> latency tracker -> "send".
    Debouncer d(6, 5000, Debouncer::Mode::Deferred);
    LatencyTracker lat(6);
    uint32_t sent = 0;

    for (uint32_t t = 1000; t <= 8000; t += 100) {
        const uint32_t raw = (t >= 1000) ? 1u : 0u;  // pressed at t=1000, no bounce
        const uint32_t deb = d.update(raw, t);
        lat.on_scan(raw, deb, t, 30000);
        if (deb != sent) {
            sent = deb;
            lat.on_report_sent(t + 50);  // report goes out 50 us later
        }
    }
    const LatencySummary s = lat.summary();
    CHECK_EQ(s.count, 1);
    CHECK_EQ(s.last_us, 5050);  // 5000 debounce + 50
}

TEST(latency_eager_press_is_tiny) {
    Debouncer d(6, 5000, Debouncer::Mode::EagerPress);
    LatencyTracker lat(6);
    const uint32_t deb = d.update(1, 2000);
    lat.on_scan(1, deb, 2000, 30000);
    lat.on_report_sent(2030);
    CHECK_EQ(lat.summary().count, 1);
    CHECK_EQ(lat.summary().last_us, 30);
}

TEST(latency_counts_from_first_contact_not_last_bounce) {
    Debouncer d(6, 5000, Debouncer::Mode::Deferred);
    LatencyTracker lat(6);
    // First contact at 0, bounces until 1500, then held.
    const uint32_t pattern[] = {1, 0, 1, 0, 1, 0, 1, 1};
    uint32_t t = 0;
    for (uint32_t raw : pattern) {
        lat.on_scan(raw, d.update(raw, t), t, 30000);
        t += 250;
    }
    // last flip was at t=1500, so accepted at 6500
    for (; t <= 6500; t += 250) lat.on_scan(1, d.update(1, t), t, 30000);
    CHECK_EQ(d.state(), 1);
    lat.on_report_sent(6500);
    CHECK_EQ(lat.summary().last_us, 6500);
}

TEST(latency_glitch_is_forgotten) {
    LatencyTracker lat(6);
    lat.on_scan(1, 0, 0, 1000);     // raw contact, never accepted
    lat.on_scan(0, 0, 500, 1000);
    lat.on_scan(0, 0, 1500, 1000);  // past give-up: dropped
    lat.on_scan(0, 1, 2000, 1000);  // (unrelated later press...)
    lat.on_report_sent(2100);
    CHECK_EQ(lat.summary().count, 1);
    CHECK_EQ(lat.summary().last_us, 100);  // ...measured from its own start
}

TEST(latency_summary_math) {
    LatencyTracker lat(6);
    const uint32_t samples[] = {100, 300, 200};
    uint32_t t = 0;
    for (uint32_t s : samples) {
        lat.on_scan(0, 0, t, 1000);
        lat.on_scan(0, 1, t + 10, 1000);  // pressed
        lat.on_report_sent(t + 10 + s);
        lat.on_scan(0, 0, t + 20000, 1000);  // released
        t += 100000;
    }
    const LatencySummary s = lat.summary();
    CHECK_EQ(s.count, 3);
    CHECK_EQ(s.min_us, 100);
    CHECK_EQ(s.max_us, 300);
    CHECK_EQ(s.avg_us, 200);
    CHECK_EQ(s.last_us, 200);
}

TEST(latency_ignores_absurd_samples) {
    LatencyTracker lat(6);
    lat.on_scan(0, 1, 0, 1000);
    lat.on_report_sent(LatencyTracker::kMaxSampleUs + 1);  // PC was asleep
    CHECK_EQ(lat.summary().count, 0);
}
