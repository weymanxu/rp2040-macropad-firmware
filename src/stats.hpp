// stats.hpp — measurements for the README: how fast the matrix is scanned, and how
// long a key press takes to reach USB.
//
// Pure logic: no Pico SDK headers, so it compiles and runs in the laptop tests.
#pragma once

#include <cstdint>

#include "debouncer.hpp"

// Scan rate and timing. Call record_scan() once per matrix scan.
class ScanStats {
public:
    void record_scan(uint32_t start_us, uint32_t end_us);
    void reset();

    uint32_t scans_per_second() const { return last_rate_; }  // from the last full second
    uint32_t max_scan_us() const { return max_scan_us_; }     // longest single scan
    uint32_t max_gap_us() const { return max_gap_us_; }       // longest wait between scans

private:
    bool have_prev_ = false;
    uint32_t prev_start_us_ = 0;
    uint32_t window_start_us_ = 0;
    uint32_t window_count_ = 0;
    uint32_t last_rate_ = 0;
    uint32_t max_scan_us_ = 0;
    uint32_t max_gap_us_ = 0;
};

struct LatencySummary {
    uint32_t count = 0;
    uint32_t min_us = 0;
    uint32_t avg_us = 0;
    uint32_t max_us = 0;
    uint32_t last_us = 0;
};

// Firmware press latency: time from the first scan that sees the switch close to the
// moment the USB report containing that press is handed to the USB hardware.
// (Doesn't include the host's 1 ms USB polling or the OS — those are outside the board.)
class LatencyTracker {
public:
    explicit LatencyTracker(uint8_t num_keys);

    // Call after every scan with the raw and debounced states.
    // give_up_us: if a raw "press" never becomes a real press within this time, it
    // was noise and is forgotten.
    void on_scan(uint32_t raw, uint32_t debounced, uint32_t now_us, uint32_t give_up_us);

    // Call right after a report was successfully sent.
    void on_report_sent(uint32_t now_us);

    // Forget presses in progress (e.g. when USB disconnects) without losing results.
    void clear_pending();
    void reset();
    LatencySummary summary() const;

    // Samples longer than this are thrown away: they happen when the PC was asleep or
    // USB wasn't connected, and would wreck the average.
    static constexpr uint32_t kMaxSampleUs = 100000;

private:
    uint8_t num_keys_;
    uint32_t mask_;
    uint32_t prev_debounced_ = 0;
    uint32_t waiting_debounce_ = 0;  // switch closed, debouncer hasn't accepted it yet
    uint32_t waiting_send_ = 0;      // debouncer accepted it, report not sent yet
    uint32_t start_us_[kMaxKeys] = {};

    uint32_t count_ = 0;
    uint32_t min_us_ = 0;
    uint32_t max_us_ = 0;
    uint32_t last_us_ = 0;
    uint64_t sum_us_ = 0;
};
