// tusb_config.h — settings for TinyUSB, the USB library in the Pico SDK.
// TinyUSB looks for a file with exactly this name; CMakeLists.txt puts src/ on
// the include path so it finds this one.
#ifndef TUSB_CONFIG_H_
#define TUSB_CONFIG_H_

#ifdef __cplusplus
extern "C" {
#endif

#ifndef CFG_TUSB_MCU
#error CFG_TUSB_MCU must be defined (the Pico SDK sets it for you)
#endif

#ifndef CFG_TUSB_OS
#define CFG_TUSB_OS OPT_OS_PICO
#endif

#define CFG_TUSB_DEBUG 0

#define BOARD_TUD_RHPORT 0   // the RP2040 has one USB port
#define CFG_TUD_ENABLED 1    // we're a device, not a host
#define CFG_TUD_MAX_SPEED OPT_MODE_FULL_SPEED

#define CFG_TUSB_MEM_SECTION
#define CFG_TUSB_MEM_ALIGN __attribute__((aligned(4)))

#define CFG_TUD_ENDPOINT0_SIZE 64

// Which USB "classes" we implement: one serial port (CDC) and one keyboard (HID).
#define CFG_TUD_CDC 1
#define CFG_TUD_HID 1
#define CFG_TUD_MSC 0
#define CFG_TUD_MIDI 0
#define CFG_TUD_VENDOR 0

// Serial port buffers. TX is bigger so 'help' and 'stats' fit in one go.
#define CFG_TUD_CDC_RX_BUFSIZE 64
#define CFG_TUD_CDC_TX_BUFSIZE 512
#define CFG_TUD_CDC_EP_BUFSIZE 64

// The keyboard report is 8 bytes.
#define CFG_TUD_HID_EP_BUFSIZE 16

#ifdef __cplusplus
}
#endif

#endif  // TUSB_CONFIG_H_
