#!/usr/bin/env python3
"""macropad.py: remap the macropad's keys and read its measurements, no reflashing.

Talks to the firmware's serial console (the "Macropad Console" port that shows up
next to the keyboard when you plug it in).

Examples:
    python macropad.py show
    python macropad.py set 0 ctrl+shift+m
    python macropad.py set 5 f13 --save
    python macropad.py debounce 2 --save
    python macropad.py mode eager
    python macropad.py stats
    python macropad.py bootloader

Needs pyserial:  pip install pyserial
"""
from __future__ import annotations

import argparse
import sys
import time

USB_VID = 0x1209  # must match usb_descriptors.c
USB_PID = 0x0001

# ---------------------------------------------------------------------------
# Key names <-> HID codes
# ---------------------------------------------------------------------------

MODIFIERS = {
    "ctrl": 0x01, "lctrl": 0x01, "control": 0x01,
    "shift": 0x02, "lshift": 0x02,
    "alt": 0x04, "lalt": 0x04, "option": 0x04,
    "gui": 0x08, "lgui": 0x08, "win": 0x08, "cmd": 0x08, "super": 0x08,
    "rctrl": 0x10, "rshift": 0x20, "ralt": 0x40, "altgr": 0x40, "rgui": 0x80,
}
MODIFIER_DISPLAY = [
    (0x01, "Ctrl"), (0x02, "Shift"), (0x04, "Alt"), (0x08, "Win"),
    (0x10, "RCtrl"), (0x20, "RShift"), (0x40, "RAlt"), (0x80, "RWin"),
]

# (code, display name, other accepted names)
_NAMED_KEYS = [
    (0x28, "Enter", ["return"]), (0x29, "Esc", ["escape"]), (0x2A, "Backspace", []),
    (0x2B, "Tab", []), (0x2C, "Space", []), (0x2D, "Minus", ["-"]), (0x2E, "Equal", ["="]),
    (0x2F, "LBracket", ["["]), (0x30, "RBracket", ["]"]), (0x31, "Backslash", ["\\"]),
    (0x33, "Semicolon", [";"]), (0x34, "Quote", ["'"]), (0x35, "Grave", ["`"]),
    (0x36, "Comma", [","]), (0x37, "Period", ["."]), (0x38, "Slash", ["/"]),
    (0x39, "CapsLock", []), (0x46, "PrintScreen", ["prtsc"]), (0x47, "ScrollLock", []),
    (0x48, "Pause", []), (0x49, "Insert", ["ins"]), (0x4A, "Home", []),
    (0x4B, "PageUp", ["pgup"]), (0x4C, "Delete", ["del"]), (0x4D, "End", []),
    (0x4E, "PageDown", ["pgdn"]), (0x4F, "Right", []), (0x50, "Left", []),
    (0x51, "Down", []), (0x52, "Up", []), (0x65, "Menu", ["app"]),
    (0xE0, "LCtrlKey", []), (0xE1, "LShiftKey", []), (0xE2, "LAltKey", []), (0xE3, "LWinKey", []),
    (0xE4, "RCtrlKey", []), (0xE5, "RShiftKey", []), (0xE6, "RAltKey", []), (0xE7, "RWinKey", []),
]


def _build_tables() -> tuple[dict[str, int], dict[int, str]]:
    by_name: dict[str, int] = {}
    display: dict[int, str] = {}

    def add(code: int, name: str, aliases: list[str]) -> None:
        display.setdefault(code, name)
        for n in [name, *aliases]:
            by_name[n.lower()] = code

    for i, ch in enumerate("abcdefghijklmnopqrstuvwxyz"):
        add(0x04 + i, ch.upper(), [])
    for i, ch in enumerate("1234567890"):
        add(0x1E + i, ch, [])
    for n in range(1, 13):
        add(0x3A + n - 1, f"F{n}", [])
    for n in range(13, 25):
        add(0x68 + n - 13, f"F{n}", [])
    for code, name, aliases in _NAMED_KEYS:
        add(code, name, aliases)
    return by_name, display


KEYCODES, KEY_DISPLAY = _build_tables()


class BindingError(ValueError):
    pass


def parse_binding(text: str) -> tuple[int, int]:
    """'ctrl+shift+m' -> (mods, code). 'none' -> (0, 0). '0x68' works as a raw code."""
    text = text.strip().lower()
    if text in ("none", "off", "nothing"):
        return 0, 0

    mods = 0
    code = 0
    for part in text.split("+"):
        part = part.strip()
        if not part:
            raise BindingError(f"empty part in '{text}' (use names like ctrl+shift+m)")
        if part in MODIFIERS:
            mods |= MODIFIERS[part]
            continue
        if part in KEYCODES:
            new_code = KEYCODES[part]
        elif part.startswith("0x"):
            try:
                new_code = int(part, 16)
            except ValueError:
                raise BindingError(f"'{part}' isn't a valid hex code") from None
            if not 0 < new_code <= 0xE7:
                raise BindingError(f"code {part} is outside 0x01-0xe7")
        else:
            raise BindingError(f"unknown key '{part}'")
        if code:
            raise BindingError("a binding can only have one non-modifier key")
        code = new_code

    if mods == 0 and code == 0:
        raise BindingError("nothing to bind")
    return mods, code


def format_binding(mods: int, code: int) -> str:
    parts = [name for bit, name in MODIFIER_DISPLAY if mods & bit]
    if code:
        parts.append(KEY_DISPLAY.get(code, f"0x{code:02x}"))
    return "+".join(parts) if parts else "(none)"


# ---------------------------------------------------------------------------
# Talking to the board
# ---------------------------------------------------------------------------


class MacropadError(RuntimeError):
    pass


def find_port() -> str:
    from serial.tools import list_ports

    matches = [p.device for p in list_ports.comports() if p.vid == USB_VID and p.pid == USB_PID]
    if not matches:
        raise MacropadError(
            "Macropad not found. Is it plugged in and running this firmware? "
            "You can also pass the port yourself, e.g. --port COM5 or --port /dev/ttyACM0"
        )
    if len(matches) > 1:
        raise MacropadError(f"More than one macropad found ({', '.join(matches)}); pick one with --port")
    return matches[0]


class Macropad:
    def __init__(self, port: str | None = None, timeout: float = 2.0, link=None):
        """link: anything with write()/readline() (a serial.Serial, or a fake in tests)."""
        if link is None:
            import serial

            # pyserial turns DTR on when it opens the port. The firmware needs that:
            # it only replies when a terminal is "connected" (DTR set).
            link = serial.Serial(port or find_port(), 115200, timeout=timeout)
            time.sleep(0.05)
            link.reset_input_buffer()
        self.link = link

    def command(self, line: str) -> list[str]:
        """Sends one command. Returns the reply lines before 'OK'; raises on 'ERR'."""
        self.link.write((line + "\n").encode("ascii"))
        lines: list[str] = []
        while True:
            raw = self.link.readline()
            if not raw:
                raise MacropadError(f"no reply to '{line}' (wrong port, or an older firmware?)")
            text = raw.decode("ascii", errors="replace").strip()
            if text == "OK":
                return lines
            if text.startswith("ERR"):
                raise MacropadError(text[3:].strip() or "error")
            lines.append(text)

    # Typed helpers -------------------------------------------------------

    def get_settings(self) -> dict:
        keys: list[tuple[int, int]] = []
        settings: dict = {"keys": keys}
        for line in self.command("get"):
            word, *rest = line.split()
            if word == "KEY":
                keys.append((int(rest[1], 16), int(rest[2], 16)))
            elif word == "DEBOUNCE_US":
                settings["debounce_us"] = int(rest[0])
            elif word == "MODE":
                settings["mode"] = rest[0]
        return settings

    def set_key(self, key: int, mods: int, code: int) -> None:
        self.command(f"set {key} 0x{mods:02x} 0x{code:02x}")

    def get_stats(self) -> dict[str, str]:
        return dict(line.split(maxsplit=1) for line in self.command("stats"))


# ---------------------------------------------------------------------------
# Command line
# ---------------------------------------------------------------------------


def _print_settings(pad: Macropad, cols: int) -> None:
    s = pad.get_settings()
    print(f"{'Key':<5}{'Position':<16}Binding")
    for i, (mods, code) in enumerate(s["keys"]):
        pos = f"row {i // cols}, col {i % cols}"
        print(f"{i:<5}{pos:<16}{format_binding(mods, code)}")
    print(f"\nDebounce: {s['debounce_us'] / 1000:g} ms ({s['mode']})")


def _print_stats(pad: Macropad) -> None:
    st = pad.get_stats()

    def ms(key: str) -> str:
        return f"{int(st[key]) / 1000:.2f} ms"

    print(f"Scan rate:      {int(st['SCANS_PER_SEC']):,} scans/s")
    print(f"Longest scan:   {st['SCAN_US_MAX']} us")
    print(f"Longest gap:    {st['GAP_US_MAX']} us between scans")
    n = int(st["LATENCY_SAMPLES"])
    if n:
        print(f"Press latency:  {n} presses  min {ms('LATENCY_US_MIN')}  avg {ms('LATENCY_US_AVG')}  "
              f"max {ms('LATENCY_US_MAX')}  (last {ms('LATENCY_US_LAST')})")
    else:
        print("Press latency:  no presses measured yet (press some keys, then run stats again)")
    print(f"Debounce:       {int(st['DEBOUNCE_US']) / 1000:g} ms ({st['MODE']})")


def main(argv: list[str] | None = None) -> int:
    p = argparse.ArgumentParser(description="Remap and measure the RP2040 macropad.")
    p.add_argument("--port", help="serial port, e.g. COM5 or /dev/ttyACM0 (default: find it)")
    p.add_argument("--cols", type=int, default=3, help="matrix columns, for 'show' (default 3)")
    sub = p.add_subparsers(dest="cmd", required=True)

    sub.add_parser("show", help="show the current keymap")

    s = sub.add_parser("set", help="change one key, e.g. set 0 ctrl+shift+m")
    s.add_argument("key", type=int)
    s.add_argument("binding")
    s.add_argument("--save", action="store_true", help="also keep it after unplugging")

    s = sub.add_parser("defaults", help="go back to the keymap built into the firmware")
    s.add_argument("--save", action="store_true")

    s = sub.add_parser("debounce", help="debounce time in milliseconds, e.g. debounce 2.5")
    s.add_argument("ms", type=float)
    s.add_argument("--save", action="store_true")

    s = sub.add_parser("mode", help="debounce mode: defer (safe) or eager (faster presses)")
    s.add_argument("mode", choices=["defer", "eager"])
    s.add_argument("--save", action="store_true")

    sub.add_parser("save", help="keep the current settings after unplugging")

    s = sub.add_parser("stats", help="scan rate and press latency")
    s.add_argument("--reset", action="store_true", help="clear the measurements")

    sub.add_parser("bootloader", help="reboot into the RPI-RP2 drive to flash new firmware")

    s = sub.add_parser("raw", help="send a console command as-is, e.g. raw help")
    s.add_argument("words", nargs="+")

    args = p.parse_args(argv)

    try:
        if args.cmd == "set":
            mods, code = parse_binding(args.binding)  # check before touching the board
        pad = Macropad(args.port)

        if args.cmd == "show":
            _print_settings(pad, args.cols)
        elif args.cmd == "set":
            pad.set_key(args.key, mods, code)
            print(f"key {args.key} -> {format_binding(mods, code)}")
        elif args.cmd == "defaults":
            pad.command("defaults")
            print("back to the built-in keymap")
        elif args.cmd == "debounce":
            pad.command(f"debounce {round(args.ms * 1000)}")
            print(f"debounce -> {args.ms:g} ms")
        elif args.cmd == "mode":
            pad.command(f"mode {args.mode}")
            print(f"mode -> {args.mode}")
        elif args.cmd == "stats":
            if args.reset:
                pad.command("stats reset")
                print("measurements cleared")
            else:
                _print_stats(pad)
        elif args.cmd == "bootloader":
            pad.command("bootloader")
            print("rebooting into the bootloader; look for the RPI-RP2 drive")
        elif args.cmd == "raw":
            for line in pad.command(" ".join(args.words)):
                print(line)
            print("OK")

        if args.cmd == "save" or getattr(args, "save", False):
            pad.command("save")
            print("saved")
    except (BindingError, MacropadError) as e:
        print(f"error: {e}", file=sys.stderr)
        return 1
    except ImportError:
        print("error: pyserial isn't installed. Run:  pip install pyserial", file=sys.stderr)
        return 1
    except OSError as e:  # includes serial.SerialException: port busy, unplugged, no permission
        print(f"error: couldn't talk to the serial port: {e}", file=sys.stderr)
        print("(is another program, like a serial monitor, already using it?)", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
