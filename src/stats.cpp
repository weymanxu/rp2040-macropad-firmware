#include "stats.hpp"

// ---------------------------------------------------------------------------
// ScanStats
// ---------------------------------------------------------------------------

void ScanStats::record_scan(uint32_t start_us, uint32_t end_us) {
    const uint32_t scan_us = end_us - start_us;
    if (scan_us > max_scan_us_) max_scan_us_ = scan_us;

    if (!have_prev_) {
        have_prev_ = true;
        window_start_us_ = start_us;
    } else {
        const uint32_t gap = start_us - prev_start_us_;
        if (gap > max_gap_us_) max_gap_us_ = gap;
    }
    prev_start_us_ = start_us;

    // Once a full second has passed, close the window. This scan belongs to the
    // NEXT window, so it's counted after the reset.
    const uint32_t elapsed = start_us - window_start_us_;
    if (elapsed >= 1000000u) {
        last_rate_ = static_cast<uint32_t>((static_cast<uint64_t>(window_count_) * 1000000u) / elapsed);
        window_start_us_ = start_us;
        window_count_ = 0;
    }
    ++window_count_;
}

// Clears the worst-case numbers. The scan rate isn't a running total, so the last
// measured value is kept rather than showing 0 for a second.
void ScanStats::reset() {
    const uint32_t rate = last_rate_;
    *this = ScanStats{};
    last_rate_ = rate;
}

// ---------------------------------------------------------------------------
// LatencyTracker
// ---------------------------------------------------------------------------

LatencyTracker::LatencyTracker(uint8_t num_keys)
    : num_keys_(num_keys > kMaxKeys ? kMaxKeys : num_keys),
      mask_(num_keys_ >= 32 ? 0xFFFFFFFFu : ((1u << num_keys_) - 1u)) {}

void LatencyTracker::on_scan(uint32_t raw, uint32_t debounced, uint32_t now_us, uint32_t give_up_us) {
    raw &= mask_;
    debounced &= mask_;

    for (uint8_t k = 0; k < num_keys_; ++k) {
        const uint32_t bit = 1u << k;
        const bool raw_down = raw & bit;
        const bool deb_down = debounced & bit;
        const bool new_press = deb_down && !(prev_debounced_ & bit);
        const bool tracking = (waiting_debounce_ | waiting_send_) & bit;

        if (!tracking) {
            if (new_press) {
                // Accepted on the same scan it was first seen (eager mode).
                start_us_[k] = now_us;
                waiting_send_ |= bit;
            } else if (raw_down && !deb_down) {
                // First contact: start the stopwatch.
                start_us_[k] = now_us;
                waiting_debounce_ |= bit;
            }
            continue;
        }

        if (waiting_debounce_ & bit) {
            if (new_press) {
                waiting_debounce_ &= ~bit;
                waiting_send_ |= bit;
            } else if (!deb_down && (now_us - start_us_[k]) > give_up_us) {
                waiting_debounce_ &= ~bit;  // never became a press: it was noise
            }
        }
    }
    prev_debounced_ = debounced;
}

void LatencyTracker::on_report_sent(uint32_t now_us) {
    for (uint8_t k = 0; k < num_keys_; ++k) {
        const uint32_t bit = 1u << k;
        if (!(waiting_send_ & bit)) continue;
        waiting_send_ &= ~bit;

        const uint32_t sample = now_us - start_us_[k];
        if (sample > kMaxSampleUs) continue;

        if (count_ == 0 || sample < min_us_) min_us_ = sample;
        if (sample > max_us_) max_us_ = sample;
        last_us_ = sample;
        sum_us_ += sample;
        ++count_;
    }
}

void LatencyTracker::clear_pending() {
    waiting_debounce_ = 0;
    waiting_send_ = 0;
}

void LatencyTracker::reset() {
    clear_pending();
    count_ = 0;
    min_us_ = max_us_ = last_us_ = 0;
    sum_us_ = 0;
}

LatencySummary LatencyTracker::summary() const {
    LatencySummary s;
    s.count = count_;
    if (count_ > 0) {
        s.min_us = min_us_;
        s.max_us = max_us_;
        s.last_us = last_us_;
        s.avg_us = static_cast<uint32_t>(sum_us_ / count_);
    }
    return s;
}
