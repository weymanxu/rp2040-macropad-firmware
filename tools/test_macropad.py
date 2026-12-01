"""Tests for macropad.py that don't need the board:  python -m unittest test_macropad"""
import unittest

from macropad import (
    BindingError,
    Macropad,
    MacropadError,
    format_binding,
    parse_binding,
)


class FakeLink:
    """Stands in for the serial port: records what was sent, replays canned replies."""

    def __init__(self, reply: str):
        self.sent = b""
        self.lines = [line.encode() + b"\n" for line in reply.splitlines()]

    def write(self, data: bytes) -> None:
        self.sent += data

    def readline(self) -> bytes:
        return self.lines.pop(0) if self.lines else b""  # b"" = timed out


class ParseBinding(unittest.TestCase):
    def test_plain_keys(self):
        self.assertEqual(parse_binding("a"), (0, 0x04))
        self.assertEqual(parse_binding("1"), (0, 0x1E))
        self.assertEqual(parse_binding("0"), (0, 0x27))
        self.assertEqual(parse_binding("F13"), (0, 0x68))
        self.assertEqual(parse_binding("f24"), (0, 0x73))
        self.assertEqual(parse_binding("enter"), (0, 0x28))

    def test_combos(self):
        self.assertEqual(parse_binding("ctrl+shift+m"), (0x03, 0x10))
        self.assertEqual(parse_binding(" Win + D "), (0x08, 0x07))
        self.assertEqual(parse_binding("ctrl+alt"), (0x05, 0))  # modifiers only

    def test_raw_hex_and_none(self):
        self.assertEqual(parse_binding("0x68"), (0, 0x68))
        self.assertEqual(parse_binding("none"), (0, 0))

    def test_errors(self):
        for bad in ["", "ctrl+", "banana", "a+b", "0xZZ", "0xE8", "0x00", "ctrl++m"]:
            with self.subTest(bad=bad), self.assertRaises(BindingError):
                parse_binding(bad)


class FormatBinding(unittest.TestCase):
    def test_round_trips(self):
        for text in ["A", "Ctrl+Shift+M", "F13", "Win+D", "Ctrl+Alt", "Enter"]:
            with self.subTest(text=text):
                self.assertEqual(format_binding(*parse_binding(text)).lower(), text.lower())

    def test_none_and_unknown(self):
        self.assertEqual(format_binding(0, 0), "(none)")
        self.assertEqual(format_binding(0, 0x99), "0x99")


class Protocol(unittest.TestCase):
    def test_get_settings(self):
        link = FakeLink("KEYS 2\nKEY 0 0x00 0x1e\nKEY 1 0x03 0x10\nDEBOUNCE_US 5000\nMODE defer\nOK")
        s = Macropad(link=link).get_settings()
        self.assertEqual(link.sent, b"get\n")
        self.assertEqual(s["keys"], [(0, 0x1E), (3, 0x10)])
        self.assertEqual(s["debounce_us"], 5000)
        self.assertEqual(s["mode"], "defer")

    def test_set_key_formats_hex(self):
        link = FakeLink("OK")
        Macropad(link=link).set_key(4, 0x03, 0x10)
        self.assertEqual(link.sent, b"set 4 0x03 0x10\n")

    def test_err_raises(self):
        with self.assertRaisesRegex(MacropadError, "key must be 0-5"):
            Macropad(link=FakeLink("ERR key must be 0-5")).command("set 9 0 4")

    def test_no_reply_raises(self):
        with self.assertRaises(MacropadError):
            Macropad(link=FakeLink("")).command("get")

    def test_stats(self):
        link = FakeLink("SCANS_PER_SEC 90000\nLATENCY_SAMPLES 3\nOK")
        st = Macropad(link=link).get_stats()
        self.assertEqual(st["SCANS_PER_SEC"], "90000")
        self.assertEqual(st["LATENCY_SAMPLES"], "3")


if __name__ == "__main__":
    unittest.main()
