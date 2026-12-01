// main.cpp — ties everything together.
//
// The main loop runs as fast as it can, forever:
//   1. let TinyUSB handle anything the computer asked for
//   2. scan the matrix (raw, bouncy readings)
//   3. debounce them into clean pressed/released states
//   4. if that changed what's pressed, send a new keyboard report
//   5. handle any console command that arrived over the serial port

#include <cstring>

#include "pico/bootrom.h"
#include "pico/stdlib.h"
#include "tusb.h"

#include "config.hpp"
#include "console.hpp"
#include "debouncer.hpp"
#include "hid_report.hpp"
#include "matrix.hpp"
#include "settings.hpp"
#include "stats.hpp"
#include "storage.hpp"

namespace {

Settings make_defaults() {
    Settings s;
    for (uint8_t k = 0; k < cfg::kNumKeys; ++k) s.keys[k] = cfg::kDefaultKeymap[k];
    s.debounce_us = cfg::kDefaultDebounceUs;
    s.debounce_mode = cfg::kDefaultDebounceMode;
    return s;
}

const Settings g_defaults = make_defaults();
Settings g_settings = g_defaults;

Matrix g_matrix;
Debouncer g_debouncer(cfg::kNumKeys, cfg::kDefaultDebounceUs, cfg::kDefaultDebounceMode);
ScanStats g_scan_stats;
LatencyTracker g_latency(cfg::kNumKeys);

KeyboardReport g_last_sent;  // what the computer currently thinks is held down

void apply_settings() {
    g_debouncer.set_debounce_us(g_settings.debounce_us);
    g_debouncer.set_mode(g_settings.debounce_mode);
}

// A raw contact that hasn't turned into a real press after this long was noise.
uint32_t latency_give_up_us() { return 2 * g_settings.debounce_us + 20000; }

// ---------------------------------------------------------------------------
// Bootloader
// ---------------------------------------------------------------------------

[[noreturn]] void reboot_to_bootloader() {
    // Keep USB running briefly so our last "OK" actually reaches the computer.
    const uint32_t start = time_us_32();
    while (time_us_32() - start < 50000) tud_task();
    reset_usb_boot(0, 0);  // reboots into the ROM bootloader; never returns
}

// Safety net for when your own firmware is broken: hold the two boot keys while
// plugging in and the board goes straight to the RPI-RP2 drive.
void check_boot_keys() {
    const uint32_t both = (1u << cfg::kBootKeyA) | (1u << cfg::kBootKeyB);
    // Require them to read as held for 30 scans in a row (~30 ms) so contact
    // bounce or noise can't trigger this by accident.
    for (int i = 0; i < 30; ++i) {
        if ((g_matrix.scan() & both) != both) return;
        sleep_ms(1);
    }
    reset_usb_boot(0, 0);
}

// ---------------------------------------------------------------------------
// Serial console
// ---------------------------------------------------------------------------

// Sends the whole string, pumping USB while the transmit buffer drains. Gives up
// after 100 ms if nobody is reading, so a closed terminal can't freeze the keys.
void serial_write(const char* text) {
    if (!tud_cdc_connected()) return;  // no terminal open (DTR not set)
    size_t left = std::strlen(text);
    const uint32_t start = time_us_32();
    while (left > 0) {
        const uint32_t sent = tud_cdc_write(text, static_cast<uint32_t>(left));
        text += sent;
        left -= sent;
        tud_cdc_write_flush();
        if (left == 0) break;
        tud_task();
        if (time_us_32() - start > 100000) return;
    }
}

void run_command(char* line) {
    static char reply[1024];
    ConsoleContext ctx{g_settings, g_defaults, cfg::kNumKeys, g_scan_stats, g_latency};
    const ConsoleAction action = handle_command(line, ctx, reply, sizeof(reply));
    apply_settings();  // in case debounce or mode changed

    switch (action) {
        case ConsoleAction::None:
            serial_write(reply);
            break;
        case ConsoleAction::Save:
            serial_write(storage_save(g_settings) ? "OK\n" : "ERR flash write failed\n");
            break;
        case ConsoleAction::ResetStats:
            g_scan_stats.reset();
            g_latency.reset();
            serial_write("OK\n");
            break;
        case ConsoleAction::Bootloader:
            serial_write("OK\n");
            reboot_to_bootloader();
    }
}

// Collects characters into a line; runs it when Enter (\r or \n) arrives.
void console_task() {
    static char line[96];
    static size_t len = 0;
    static bool too_long = false;

    while (tud_cdc_available()) {
        const int32_t c = tud_cdc_read_char();
        if (c < 0) break;

        if (c == '\r' || c == '\n') {
            if (too_long) {
                serial_write("ERR line too long\n");
            } else if (len > 0) {
                line[len] = '\0';
                run_command(line);
            }
            len = 0;
            too_long = false;
        } else if (len < sizeof(line) - 1) {
            line[len++] = static_cast<char>(c);
        } else {
            too_long = true;
        }
    }
}

// ---------------------------------------------------------------------------
// Keyboard
// ---------------------------------------------------------------------------

void send_keys(uint32_t pressed) {
    static uint32_t prev_pressed = 0;
    const uint32_t new_presses = pressed & ~prev_pressed;
    prev_pressed = pressed;

    const KeyboardReport report = build_report(pressed, g_settings.keys, cfg::kNumKeys);
    if (report == g_last_sent) return;  // nothing new to tell the computer

    if (tud_suspended()) {
        // Computer is asleep: a new press asks it to wake up (if it allows that).
        // The report itself goes out once it's awake.
        if (new_presses) tud_remote_wakeup();
        return;
    }
    if (!tud_hid_ready()) return;  // last report still in flight (or not plugged in)

    if (tud_hid_keyboard_report(0, report.mods, report.codes)) {
        g_last_sent = report;
        g_latency.on_report_sent(time_us_32());
    }
}

}  // namespace

// ---------------------------------------------------------------------------
// TinyUSB callbacks (TinyUSB calls these by name, so they must be extern "C")
// ---------------------------------------------------------------------------

extern "C" void tud_mount_cb(void) {
    // Freshly connected: the computer assumes nothing is pressed.
    g_last_sent = KeyboardReport{};
    g_latency.clear_pending();
}

extern "C" void tud_umount_cb(void) {
    g_last_sent = KeyboardReport{};
    g_latency.clear_pending();
}

// The computer asked to read a report directly. Not needed for a keyboard.
extern "C" uint16_t tud_hid_get_report_cb(uint8_t, uint8_t, hid_report_type_t, uint8_t*, uint16_t) {
    return 0;
}

// The computer sent us something, e.g. the Caps Lock / Num Lock LED state.
// The macropad has no LEDs, so we ignore it.
extern "C" void tud_hid_set_report_cb(uint8_t, uint8_t, hid_report_type_t, uint8_t const*, uint16_t) {}

// ---------------------------------------------------------------------------

int main() {
    // Settings from flash if you've saved some, otherwise the defaults in config.hpp.
    storage_load(g_settings);
    apply_settings();

    g_matrix.init();
    check_boot_keys();

    tusb_rhport_init_t usb{};
    usb.role = TUSB_ROLE_DEVICE;
    usb.speed = TUSB_SPEED_FULL;
    tusb_init(BOARD_TUD_RHPORT, &usb);

    while (true) {
        tud_task();

        const uint32_t start = time_us_32();
        const uint32_t raw = g_matrix.scan();
        const uint32_t now = time_us_32();
        g_scan_stats.record_scan(start, now);

        const uint32_t pressed = g_debouncer.update(raw, now);
        g_latency.on_scan(raw, pressed, now, latency_give_up_us());

        send_keys(pressed);
        console_task();
    }
}
