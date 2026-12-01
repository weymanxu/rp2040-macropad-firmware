#include "console.hpp"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>

namespace {

constexpr int kMaxWords = 5;

// Appends formatted text to a fixed buffer without ever overflowing it.
class Reply {
public:
    Reply(char* buf, size_t cap) : buf_(buf), cap_(cap) {
        if (cap_ > 0) buf_[0] = '\0';
    }

#if defined(__GNUC__)
    __attribute__((format(printf, 2, 3)))
#endif
    void add(const char* fmt, ...) {
        if (len_ + 1 >= cap_) return;
        va_list args;
        va_start(args, fmt);
        const int n = std::vsnprintf(buf_ + len_, cap_ - len_, fmt, args);
        va_end(args);
        if (n < 0) return;
        len_ += static_cast<size_t>(n);
        if (len_ >= cap_) len_ = cap_ - 1;  // got cut off; buffer is still terminated
    }

private:
    char* buf_;
    size_t cap_;
    size_t len_ = 0;
};

char lower(char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; }

// Case-insensitive string compare (strcasecmp isn't available everywhere).
bool same(const char* a, const char* b) {
    while (*a && *b) {
        if (lower(*a) != lower(*b)) return false;
        ++a;
        ++b;
    }
    return *a == *b;
}

// "30" -> 30, "0x1e" -> 30. Rejects empty strings, junk and anything over 32 bits.
bool parse_number(const char* text, uint32_t& value) {
    int base = 10;
    if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
        base = 16;
        text += 2;
    }
    if (*text == '\0' || *text == '-' || *text == '+') return false;
    char* end = nullptr;
    const unsigned long long v = std::strtoull(text, &end, base);
    if (*end != '\0' || v > 0xFFFFFFFFull) return false;
    value = static_cast<uint32_t>(v);
    return true;
}

// Splits on spaces/tabs in place. Returns the word count, or -1 if there are too many.
int split_words(char* line, char* words[kMaxWords]) {
    int count = 0;
    char* p = line;
    while (*p) {
        while (*p == ' ' || *p == '\t') *p++ = '\0';
        if (!*p) break;
        if (count == kMaxWords) return -1;
        words[count++] = p;
        while (*p && *p != ' ' && *p != '\t') ++p;
    }
    return count;
}

const char* mode_name(Debouncer::Mode mode) {
    return mode == Debouncer::Mode::EagerPress ? "eager" : "defer";
}

void print_help(Reply& r) {
    r.add("COMMANDS\n");
    r.add("  get                      show keymap and debounce settings\n");
    r.add("  set <key> <mods> <code>  change one key (numbers can be hex, e.g. 0x1e)\n");
    r.add("  debounce <us>            debounce time in microseconds (0-%lu)\n",
          static_cast<unsigned long>(kMaxDebounceUs));
    r.add("  mode defer|eager         debounce mode\n");
    r.add("  defaults                 back to the built-in keymap (until you save)\n");
    r.add("  save                     keep settings after unplugging\n");
    r.add("  stats                    scan rate and press latency\n");
    r.add("  stats reset              clear the measurements\n");
    r.add("  version                  firmware version\n");
    r.add("  bootloader               reboot into the USB bootloader (RPI-RP2 drive)\n");
    r.add("OK\n");
}

void print_settings(Reply& r, const ConsoleContext& ctx) {
    r.add("KEYS %u\n", static_cast<unsigned>(ctx.num_keys));
    for (uint8_t k = 0; k < ctx.num_keys; ++k) {
        const KeyAction& a = ctx.settings.keys[k];
        r.add("KEY %u 0x%02x 0x%02x\n", static_cast<unsigned>(k), a.mods, a.code);
    }
    r.add("DEBOUNCE_US %lu\n", static_cast<unsigned long>(ctx.settings.debounce_us));
    r.add("MODE %s\n", mode_name(ctx.settings.debounce_mode));
    r.add("OK\n");
}

void print_stats(Reply& r, const ConsoleContext& ctx) {
    const ScanStats& s = ctx.scan_stats;
    const LatencySummary l = ctx.latency.summary();
    r.add("SCANS_PER_SEC %lu\n", static_cast<unsigned long>(s.scans_per_second()));
    r.add("SCAN_US_MAX %lu\n", static_cast<unsigned long>(s.max_scan_us()));
    r.add("GAP_US_MAX %lu\n", static_cast<unsigned long>(s.max_gap_us()));
    r.add("LATENCY_SAMPLES %lu\n", static_cast<unsigned long>(l.count));
    r.add("LATENCY_US_MIN %lu\n", static_cast<unsigned long>(l.min_us));
    r.add("LATENCY_US_AVG %lu\n", static_cast<unsigned long>(l.avg_us));
    r.add("LATENCY_US_MAX %lu\n", static_cast<unsigned long>(l.max_us));
    r.add("LATENCY_US_LAST %lu\n", static_cast<unsigned long>(l.last_us));
    r.add("DEBOUNCE_US %lu\n", static_cast<unsigned long>(ctx.settings.debounce_us));
    r.add("MODE %s\n", mode_name(ctx.settings.debounce_mode));
    r.add("OK\n");
}

}  // namespace

ConsoleAction handle_command(char* line, ConsoleContext& ctx, char* out, size_t out_len) {
    Reply r(out, out_len);
    char* w[kMaxWords] = {};
    const int n = split_words(line, w);

    if (n < 0) {
        r.add("ERR too many words\n");
        return ConsoleAction::None;
    }
    if (n == 0) return ConsoleAction::None;  // blank line: say nothing

    const char* cmd = w[0];

    if (same(cmd, "help") || same(cmd, "?")) {
        print_help(r);
    } else if (same(cmd, "get") && n == 1) {
        print_settings(r, ctx);
    } else if (same(cmd, "set")) {
        uint32_t key = 0, mods = 0, code = 0;
        if (n != 4) {
            r.add("ERR usage: set <key> <mods> <code>\n");
        } else if (!parse_number(w[1], key) || key >= ctx.num_keys) {
            r.add("ERR key must be 0-%u\n", static_cast<unsigned>(ctx.num_keys - 1));
        } else if (!parse_number(w[2], mods) || mods > 0xFF) {
            r.add("ERR mods must be 0x00-0xff\n");
        } else if (!parse_number(w[3], code) || code > kLastModifierCode) {
            r.add("ERR code must be 0x00-0x%02x\n", kLastModifierCode);
        } else {
            ctx.settings.keys[key].mods = static_cast<uint8_t>(mods);
            ctx.settings.keys[key].code = static_cast<uint8_t>(code);
            r.add("OK\n");
        }
    } else if (same(cmd, "debounce")) {
        uint32_t us = 0;
        if (n != 2 || !parse_number(w[1], us) || us > kMaxDebounceUs) {
            r.add("ERR usage: debounce <0-%lu microseconds>\n", static_cast<unsigned long>(kMaxDebounceUs));
        } else {
            ctx.settings.debounce_us = us;
            r.add("OK\n");
        }
    } else if (same(cmd, "mode")) {
        if (n == 2 && same(w[1], "defer")) {
            ctx.settings.debounce_mode = Debouncer::Mode::Deferred;
            r.add("OK\n");
        } else if (n == 2 && same(w[1], "eager")) {
            ctx.settings.debounce_mode = Debouncer::Mode::EagerPress;
            r.add("OK\n");
        } else {
            r.add("ERR usage: mode defer|eager\n");
        }
    } else if (same(cmd, "defaults") && n == 1) {
        ctx.settings = ctx.defaults;
        r.add("OK\n");
    } else if (same(cmd, "save") && n == 1) {
        return ConsoleAction::Save;
    } else if (same(cmd, "stats") && n == 1) {
        print_stats(r, ctx);
    } else if (same(cmd, "stats") && n == 2 && same(w[1], "reset")) {
        return ConsoleAction::ResetStats;
    } else if (same(cmd, "version") && n == 1) {
        r.add("VERSION macropad-fw %s\n", kFirmwareVersion);
        r.add("OK\n");
    } else if (same(cmd, "bootloader") && n == 1) {
        return ConsoleAction::Bootloader;
    } else {
        r.add("ERR unknown command '%s' (try 'help')\n", cmd);
    }
    return ConsoleAction::None;
}
