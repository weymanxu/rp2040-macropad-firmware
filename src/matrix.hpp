// matrix.hpp — reads the 2x3 key matrix.
//
// The 6 switches share 5 wires instead of needing 6. To read them, the firmware
// drives one "strobe" line low at a time and checks which "sense" lines get pulled
// low through a closed switch (and its diode). Every other line idles as an input
// with a pull-up, so it reads high (1) unless a pressed key connects it to the
// strobe line that's currently low.
#pragma once

#include <cstdint>

class Matrix {
public:
    // Sets up every row/column pin. Call once at startup.
    void init();

    // Scans every key once. Returns a bitmask: bit (row * cols + col) is set when
    // that switch is closed. These are raw readings and will bounce.
    uint32_t scan();
};
