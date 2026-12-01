// storage.hpp — keeps Settings in the last 4 KB sector of the flash chip so they
// survive unplugging. The program itself lives at the start of flash, far away.
#pragma once

#include "settings.hpp"

// Fills `out` from flash. Returns false if nothing valid has been saved yet
// (e.g. first boot), in which case `out` is left unchanged.
bool storage_load(Settings& out);

// Erases the settings sector and writes `settings` to it. Takes ~50 ms, during which
// the keys aren't scanned. Returns false if the write failed or didn't verify.
bool storage_save(const Settings& settings);
