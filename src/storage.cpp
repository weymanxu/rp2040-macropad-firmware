#include "storage.hpp"

#include <cstring>

#include "hardware/flash.h"
#include "pico/flash.h"

// Provided by the SDK's linker script: the address just past the end of our program.
extern "C" char __flash_binary_end;

namespace {

// Last sector of flash. PICO_FLASH_SIZE_BYTES comes from the board setting in
// CMakeLists.txt (2 MB for "pico"). If your flash chip is smaller, fix the board
// setting, or this will point past the end of the chip.
constexpr uint32_t kSettingsOffset = PICO_FLASH_SIZE_BYTES - FLASH_SECTOR_SIZE;

static_assert(kSettingsBlobSize <= FLASH_PAGE_SIZE, "settings must fit in one 256-byte page");

const uint8_t* settings_in_flash() {
    // Flash is memory-mapped starting at XIP_BASE, so reading it is just a pointer.
    return reinterpret_cast<const uint8_t*>(XIP_BASE + kSettingsOffset);
}

struct WriteJob {
    uint8_t page[FLASH_PAGE_SIZE];
};

// Runs with interrupts off and nothing else touching flash (see flash_safe_execute).
void erase_and_program(void* param) {
    auto* job = static_cast<WriteJob*>(param);
    flash_range_erase(kSettingsOffset, FLASH_SECTOR_SIZE);
    flash_range_program(kSettingsOffset, job->page, FLASH_PAGE_SIZE);
}

}  // namespace

bool storage_load(Settings& out) {
    return decode_settings(settings_in_flash(), kSettingsBlobSize, out);
}

bool storage_save(const Settings& settings) {
    // Never erase a sector the program itself is sitting in.
    const uintptr_t program_end = reinterpret_cast<uintptr_t>(&__flash_binary_end) - XIP_BASE;
    if (program_end > kSettingsOffset) return false;

    static WriteJob job;  // static: 256 bytes is a lot to put on the stack
    std::memset(job.page, 0xFF, sizeof(job.page));  // 0xFF = "unwritten" for flash
    if (encode_settings(settings, job.page, sizeof(job.page)) == 0) return false;

    // flash_safe_execute pauses everything that might run code from flash while the
    // chip is busy erasing. The timeout only matters if the second core were in use.
    if (flash_safe_execute(erase_and_program, &job, 100) != PICO_OK) return false;

    // Read it back to make sure it actually stuck.
    return std::memcmp(settings_in_flash(), job.page, kSettingsBlobSize) == 0;
}
