# RP2040 Macropad Firmware

<img width="3024" height="1946" alt="Macropad" src="https://github.com/user-attachments/assets/2659f380-fabc-49af-8d06-3527c8d5b9c8" />

Custom C++ firmware for my 6-key macropad, built on the Raspberry Pi Pico SDK and
TinyUSB. It replaces QMK.

- Scans a 2×3 diode matrix at ~91,000 scans/s, with two debounce modes you can switch live
- Shows up as a USB keyboard (boot-protocol compatible, 1 ms polling) **and** a serial port
- Remap keys at runtime from a Python tool, saved to flash, no reflashing
- Measures its own scan rate and key-press latency
- Hold two keys while plugging in to jump to the bootloader
- Logic is unit-tested on a laptop (46 tests), no board needed

## Results

Measured on the real board with `macropad.py stats` (about 20 presses per run):

| Debounce mode | Scan rate      | Avg press latency | Max press latency |
|---------------|----------------|-------------------|-------------------|
| defer, 5 ms   | 90,908 scans/s | 5.04 ms           | 5.37 ms           |
| eager, 5 ms   | 90,908 scans/s | 0.01 ms           | 0.02 ms           |

Switching from deferred to eager-press debouncing cut firmware press latency from
5.04 ms to 0.01 ms, with no double-registered presses in testing. In defer mode almost
all of the latency is the 5 ms debounce wait itself.

Latency is measured by the firmware: from the first scan that sees the switch close to
the moment the USB report is sent. It doesn't include the computer's 1 ms USB polling
or the OS.

## Hardware

<img width="1365" height="897" alt="KiCad_render" src="https://github.com/user-attachments/assets/bd2e1189-7693-457a-9513-6c5fa04003b8" />

- Raspberry Pi Pico (RP2040) on a custom 2-layer PCB designed in KiCad
- 6 switches in a 2×3 matrix, 1N4148 diode per key, diodes facing the columns (ROW2COL)
- KiCad schematic and PCB files are in [`hardware/`](hardware/)

| Signal | GPIO |
|--------|------|
| ROW0   | 2    |
| ROW1   | 3    |
| COL0   | 4    |
| COL1   | 5    |
| COL2   | 6    |

The board was first brought up on QMK to confirm the wiring and all six keys, then
moved to this firmware.

## What's in here

```
hardware/             KiCad schematic, PCB and project files
src/
  config.hpp          board settings: pins, diode direction, default keymap
  main.cpp            main loop: scan → debounce → USB report → console
  matrix.*            drives rows / reads columns
  debouncer.*         turns bouncy readings into clean presses   (pure logic)
  hid_report.*        builds the 8-byte USB keyboard report      (pure logic)
  settings.*          settings + how they're packed for flash    (pure logic)
  stats.*             scan rate and latency measurement          (pure logic)
  console.*           text commands over the serial port         (pure logic)
  storage.*           saves settings to the last flash sector
  usb_descriptors.c   how the board describes itself over USB
  tusb_config.h       TinyUSB settings
tests/                laptop tests for everything marked "pure logic"
tools/macropad.py     remap / measure from your computer
```

## How it works

1. **Scan:** each row is driven low in turn; a column that reads low has a pressed key at
   that row. After releasing a row, the firmware waits for the columns to float back high
   before driving the next one, or a key can "ghost" onto the next row.
2. **Debounce:** switch contacts bounce for a few ms. In defer mode a change only counts
   once the reading has been steady for the debounce time; eager mode accepts a press
   immediately and only makes releases wait.
3. **Report:** whenever the set of pressed keys changes, the firmware sends the full
   keyboard state (modifier byte + up to 6 key codes) and the computer works out what changed.
4. **Console:** the same USB connection also carries a serial port, so settings can change
   while the keyboard keeps working.

## Build and flash

1. Install [VS Code](https://code.visualstudio.com/) and the **Raspberry Pi Pico** extension.
2. In the extension, choose **Import Project**, pick this folder, then **Compile Project**.
   The output is `build/macropad.uf2`.
3. Enter boot mode: hold BOOTSEL while plugging in, or (once this firmware is on the board)
   hold **top-left + bottom-right** while plugging in, or run `py tools/macropad.py bootloader`.
4. Drag `macropad.uf2` onto the **RPI-RP2** drive. The board reboots by itself.

By default the keys type `1`–`6`. To go back to QMK, enter boot mode and drag a QMK `.uf2` on instead.

**Using a different board:** edit `src/config.hpp` with your pins and diode direction
(QMK's `GP26` is just `26` here), and see the top of `CMakeLists.txt` if your flash chip
isn't the Pico's 2 MB W25Q.

## Remap keys

```bash
py -m pip install pyserial
cd tools
py macropad.py show                    # current keymap
py macropad.py set 0 ctrl+shift+m      # key 0 = Ctrl+Shift+M
py macropad.py set 5 f13 --save        # --save keeps it after unplugging
py macropad.py defaults --save         # back to the keymap in config.hpp
```

Key numbers go row by row: top row 0 1 2, bottom row 3 4 5. Names: `a`–`z`, `0`–`9`,
`f1`–`f24`, `enter`, `esc`, `tab`, `space`, `up`/`down`/`left`/`right`, `home`, `end`, …
plus modifiers `ctrl`, `shift`, `alt`, `win`. F13–F24 are handy: nothing else uses them,
so you can bind them to anything in your apps.

You can also type commands into any serial monitor (`help` lists them).

## Measure it

```bash
py macropad.py mode eager           # or: mode defer
py macropad.py debounce 5           # debounce time in ms
py macropad.py stats --reset
# ...press keys about 20 times...
py macropad.py stats
```

## Tests

The debouncer, report builder, settings format, stats and console have no hardware
code in them, so they compile and run on a normal PC (here with MSYS2 MinGW gcc):

```bash
cmake -S tests -B build-tests -G Ninja
cmake --build build-tests
./build-tests/run_tests          # 46 tests, 0 failed

cd tools && py -m unittest test_macropad   # 11 tests, OK
```

## Troubleshooting

| Problem | Likely cause |
|---|---|
| Build error about `MACROPAD_PINS_CHECKED` | Set it to `1` in `config.hpp` once the pins are right |
| Board flashes but nothing happens / no new devices | Flash chip setting, see `CMakeLists.txt` |
| No keys work | Wrong pins, or diode direction backwards |
| Keys come out in the wrong places | Rows and columns swapped in `config.hpp` |
| `macropad.py`: "not found" | Pass the port: `--port COM5` (Windows) or `--port /dev/ttyACM0` |
| Serial monitor gets no replies | Turn on DTR in the serial monitor |
| Changed `kDefaultKeymap` but nothing changed | A saved keymap wins: `macropad.py defaults --save` |

## Notes

Getting the toolchain running on Windows took more debugging than the firmware itself: Smart App Control blocked QMK's tools, and Python wasn't on PATH. Bringing the board up on QMK first paid off, because when the custom firmware ran I already knew the hardware was good, so any problem would have been in the code.
