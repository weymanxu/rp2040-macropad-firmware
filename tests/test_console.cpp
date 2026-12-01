// Tests for the serial console commands.
#include <cstring>
#include <string>

#include "check.hpp"
#include "console.hpp"

namespace {

struct Fixture {
    Settings settings;
    Settings defaults;
    ScanStats scan;
    LatencyTracker latency{6};
    char out[1024];

    Fixture() {
        defaults.keys[0] = {0, 0x1E};
        defaults.debounce_us = 5000;
        settings = defaults;
    }

    // Runs one command and returns the reply text.
    std::string run(const char* command, ConsoleAction* action = nullptr) {
        char line[128];
        std::strncpy(line, command, sizeof(line) - 1);
        line[sizeof(line) - 1] = '\0';
        ConsoleContext ctx{settings, defaults, 6, scan, latency};
        const ConsoleAction a = handle_command(line, ctx, out, sizeof(out));
        if (action) *action = a;
        return out;
    }
};

bool ends_with(const std::string& s, const std::string& tail) {
    return s.size() >= tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0;
}

bool starts_with(const std::string& s, const std::string& head) { return s.rfind(head, 0) == 0; }

}  // namespace

TEST(get_lists_every_key) {
    Fixture f;
    const std::string r = f.run("get");
    CHECK(r.find("KEYS 6\n") != std::string::npos);
    CHECK(r.find("KEY 0 0x00 0x1e\n") != std::string::npos);
    CHECK(r.find("KEY 5 0x00 0x00\n") != std::string::npos);
    CHECK(r.find("DEBOUNCE_US 5000\n") != std::string::npos);
    CHECK(r.find("MODE defer\n") != std::string::npos);
    CHECK(ends_with(r, "OK\n"));
}

TEST(set_accepts_hex_and_decimal) {
    Fixture f;
    CHECK(f.run("set 2 0x03 0x10") == "OK\n");
    CHECK_EQ(f.settings.keys[2].mods, 0x03);
    CHECK_EQ(f.settings.keys[2].code, 0x10);
    CHECK(f.run("set 3 0 104") == "OK\n");
    CHECK_EQ(f.settings.keys[3].code, 104);
}

TEST(set_rejects_bad_input) {
    Fixture f;
    CHECK(starts_with(f.run("set 6 0 4"), "ERR"));      // only keys 0-5
    CHECK(starts_with(f.run("set 0 0x100 4"), "ERR"));  // mods too big
    CHECK(starts_with(f.run("set 0 0 0xE8"), "ERR"));   // past the last key code
    CHECK(starts_with(f.run("set 0 0 banana"), "ERR"));
    CHECK(starts_with(f.run("set 0 0"), "ERR"));
    CHECK(starts_with(f.run("set -1 0 4"), "ERR"));
    CHECK(starts_with(f.run("set 0x 0 4"), "ERR"));
    CHECK_EQ(f.settings.keys[0].code, 0x1E);  // nothing changed
}

TEST(commands_are_case_insensitive_and_spacing_tolerant) {
    Fixture f;
    CHECK(f.run("  SET   1\t0  0x05 ") == "OK\n");
    CHECK_EQ(f.settings.keys[1].code, 0x05);
}

TEST(debounce_and_mode) {
    Fixture f;
    CHECK(f.run("debounce 2500") == "OK\n");
    CHECK_EQ(f.settings.debounce_us, 2500);
    CHECK(starts_with(f.run("debounce 50001"), "ERR"));
    CHECK(f.run("mode eager") == "OK\n");
    CHECK(f.settings.debounce_mode == Debouncer::Mode::EagerPress);
    CHECK(starts_with(f.run("mode fast"), "ERR"));
}

TEST(defaults_restores) {
    Fixture f;
    f.run("set 0 0 0x04");
    f.run("debounce 100");
    CHECK(f.run("defaults") == "OK\n");
    CHECK_EQ(f.settings.keys[0].code, 0x1E);
    CHECK_EQ(f.settings.debounce_us, 5000);
}

TEST(hardware_commands_are_handed_back) {
    Fixture f;
    ConsoleAction a = ConsoleAction::None;
    CHECK(f.run("save", &a).empty());
    CHECK(a == ConsoleAction::Save);
    f.run("bootloader", &a);
    CHECK(a == ConsoleAction::Bootloader);
    f.run("stats reset", &a);
    CHECK(a == ConsoleAction::ResetStats);
}

TEST(stats_report) {
    Fixture f;
    const std::string r = f.run("stats");
    CHECK(r.find("SCANS_PER_SEC ") != std::string::npos);
    CHECK(r.find("LATENCY_SAMPLES 0\n") != std::string::npos);
    CHECK(ends_with(r, "OK\n"));
}

TEST(help_and_version_and_unknown) {
    Fixture f;
    CHECK(ends_with(f.run("help"), "OK\n"));
    CHECK(f.run("version").find("VERSION macropad-fw") == 0);
    CHECK(starts_with(f.run("dance"), "ERR unknown command 'dance'"));
    CHECK(f.run("").empty());
    CHECK(f.run("   ").empty());
    CHECK(starts_with(f.run("a b c d e f"), "ERR"));
}

TEST(reply_never_overflows_a_small_buffer) {
    Settings s, d;
    ScanStats scan;
    LatencyTracker lat(6);
    ConsoleContext ctx{s, d, 6, scan, lat};
    char line[] = "help";
    char tiny[16];
    std::memset(tiny, 'x', sizeof(tiny));
    handle_command(line, ctx, tiny, sizeof(tiny));
    CHECK(std::memchr(tiny, '\0', sizeof(tiny)) != nullptr);
}
