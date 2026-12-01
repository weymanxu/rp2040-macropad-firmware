// usb_descriptors.c — how the macropad introduces itself to the computer.
//
// When you plug in a USB device, the computer asks "what are you?" and the device
// answers with descriptors: small fixed-format tables. Ours say:
//   - I'm one device with two functions (a "composite" device):
//       interfaces 0+1: a serial port (CDC), used for the remap console
//       interface 2:    a keyboard (HID), boot-protocol compatible so it also works
//                       in BIOS / boot menus
//   - here are my names (manufacturer, product, serial number)
//
// Adapted from pico-examples/usb/device/dev_hid_composite,
// Copyright (c) 2019 Ha Thach (tinyusb.org), MIT License.
// This file is C rather than C++ because TinyUSB's descriptor macros rely on C
// syntax (designated initializers inside arrays).

#include <string.h>

#include "pico/unique_id.h"
#include "tusb.h"

// pid.codes test VID/PID: free to use for personal, non-distributed hardware.
// If you ever sell these, register your own at https://pid.codes.
#define USB_VID 0x1209
#define USB_PID 0x0001
#define USB_BCD 0x0200  // USB 2.0

// ---------------------------------------------------------------------------
// Device descriptor
// ---------------------------------------------------------------------------
static tusb_desc_device_t const desc_device = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = USB_BCD,

    // "Miscellaneous / Interface Association": required for a composite device
    // that contains a CDC serial port, otherwise Windows won't load the driver.
    .bDeviceClass = TUSB_CLASS_MISC,
    .bDeviceSubClass = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,

    .idVendor = USB_VID,
    .idProduct = USB_PID,
    .bcdDevice = 0x0100,  // firmware version 1.00

    .iManufacturer = 1,
    .iProduct = 2,
    .iSerialNumber = 3,
    .bNumConfigurations = 1,
};

uint8_t const *tud_descriptor_device_cb(void) { return (uint8_t const *)&desc_device; }

// ---------------------------------------------------------------------------
// HID report descriptor: the standard 6-key keyboard (+ LED output report)
// ---------------------------------------------------------------------------
static uint8_t const desc_hid_report[] = {TUD_HID_REPORT_DESC_KEYBOARD()};

uint8_t const *tud_hid_descriptor_report_cb(uint8_t instance) {
    (void)instance;
    return desc_hid_report;
}

// ---------------------------------------------------------------------------
// Configuration descriptor: lists the interfaces and their endpoints
// ---------------------------------------------------------------------------
enum {
    ITF_NUM_CDC = 0,
    ITF_NUM_CDC_DATA,
    ITF_NUM_HID,
    ITF_NUM_TOTAL,
};

enum {
    STRID_LANGID = 0,
    STRID_MANUFACTURER,
    STRID_PRODUCT,
    STRID_SERIAL,
    STRID_CDC,
    STRID_HID,
};

// Endpoint addresses: 0x8_ = device-to-computer (IN), 0x0_ = computer-to-device (OUT)
#define EPNUM_CDC_NOTIF 0x81
#define EPNUM_CDC_OUT 0x02
#define EPNUM_CDC_IN 0x82
#define EPNUM_HID 0x83

#define CONFIG_TOTAL_LEN (TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN + TUD_HID_DESC_LEN)

static uint8_t const desc_configuration[] = {
    // config number, interface count, string index, total length, attributes, max power (mA)
    TUD_CONFIG_DESCRIPTOR(1, ITF_NUM_TOTAL, 0, CONFIG_TOTAL_LEN, TUSB_DESC_CONFIG_ATT_REMOTE_WAKEUP, 100),

    // interface, string, notification EP + size, data OUT EP, data IN EP, packet size
    TUD_CDC_DESCRIPTOR(ITF_NUM_CDC, STRID_CDC, EPNUM_CDC_NOTIF, 8, EPNUM_CDC_OUT, EPNUM_CDC_IN, 64),

    // interface, string, boot protocol, report descriptor length, EP, size, poll interval (ms)
    // Poll interval 1 ms = the computer asks for key changes 1000 times a second,
    // the fastest full-speed USB allows.
    TUD_HID_DESCRIPTOR(ITF_NUM_HID, STRID_HID, HID_ITF_PROTOCOL_KEYBOARD, sizeof(desc_hid_report), EPNUM_HID,
                       CFG_TUD_HID_EP_BUFSIZE, 1),
};

uint8_t const *tud_descriptor_configuration_cb(uint8_t index) {
    (void)index;  // only one configuration
    return desc_configuration;
}

// ---------------------------------------------------------------------------
// String descriptors (shown in Device Manager / System Information)
// ---------------------------------------------------------------------------
static char const *const string_desc_arr[] = {
    NULL,               // 0: language (handled below)
    "Weyman Xu",        // 1: manufacturer
    "RP2040 Macropad",  // 2: product
    NULL,               // 3: serial number (from the flash chip's unique ID)
    "Macropad Console", // 4: serial port interface
    "Macropad Keys",    // 5: keyboard interface
};

static uint16_t desc_str[32 + 1];

uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    (void)langid;
    size_t chr_count = 0;

    if (index == STRID_LANGID) {
        desc_str[1] = 0x0409;  // English (US)
        chr_count = 1;
    } else {
        char serial[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
        const char *str = NULL;

        if (index == STRID_SERIAL) {
            pico_get_unique_board_id_string(serial, sizeof(serial));
            str = serial;
        } else if (index < sizeof(string_desc_arr) / sizeof(string_desc_arr[0])) {
            str = string_desc_arr[index];
        }
        if (str == NULL) return NULL;  // e.g. Windows asking for index 0xEE

        // USB strings are UTF-16, so widen each ASCII character.
        chr_count = strlen(str);
        const size_t max_count = sizeof(desc_str) / sizeof(desc_str[0]) - 1;
        if (chr_count > max_count) chr_count = max_count;
        for (size_t i = 0; i < chr_count; ++i) desc_str[1 + i] = (uint16_t)str[i];
    }

    // First word: total length in bytes + descriptor type
    desc_str[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (2 * chr_count + 2));
    return desc_str;
}
