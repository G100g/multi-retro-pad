// Descrittori USB.
//   Modalità singola:     1 gamepad HID
//   Modalità multiplayer: MAX_PLAYERS gamepad HID (un'interfaccia ciascuno,
//                         così Linux/Windows/RetroArch li vedono come pad separati)
// Ogni gamepad: 6 assi, 1 hat, 32 tasti, polling 1 ms.
#include <string.h>
#include "tusb.h"
#include "config.h"
#include "usb_gamepads.h"

// pid.codes: 0x1209/0x0001 è il PID "di test", ok per uso personale.
// Se pubblichi il progetto richiedi un PID tuo su pid.codes (gratis per open source).
#define USB_VID 0x1209
#define USB_PID 0x0001

uint8_t usb_gamepad_count = 1;

static tusb_desc_device_t desc_device = {
    .bLength            = sizeof(tusb_desc_device_t),
    .bDescriptorType    = TUSB_DESC_DEVICE,
    .bcdUSB             = 0x0200,
    .bDeviceClass       = 0x00,
    .bDeviceSubClass    = 0x00,
    .bDeviceProtocol    = 0x00,
    .bMaxPacketSize0    = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor           = USB_VID,
    .idProduct          = USB_PID,
    .bcdDevice          = 0x0100,
    .iManufacturer      = 0x01,
    .iProduct           = 0x02,
    .iSerialNumber      = 0x03,
    .bNumConfigurations = 0x01,
};

const uint8_t *tud_descriptor_device_cb(void) {
    // Versione e seriale diversi per le due modalità: Windows mette in cache
    // i descrittori per dispositivo, così non confonde le due configurazioni.
    desc_device.bcdDevice = (uint16_t)(0x0100 | usb_gamepad_count);
    return (const uint8_t *)&desc_device;
}

static const uint8_t desc_hid_report[] = {
    TUD_HID_REPORT_DESC_GAMEPAD()
};

const uint8_t *tud_hid_descriptor_report_cb(uint8_t instance) {
    (void)instance;
    return desc_hid_report;
}

#define HID_DESC(n) \
    TUD_HID_DESCRIPTOR(n, 0, HID_ITF_PROTOCOL_NONE, sizeof(desc_hid_report), \
                       0x81 + n, CFG_TUD_HID_EP_BUFSIZE, 1)

static const uint8_t desc_config_single[] = {
    TUD_CONFIG_DESCRIPTOR(1, 1, 0, TUD_CONFIG_DESC_LEN + 1 * TUD_HID_DESC_LEN, 0x00, 100),
    HID_DESC(0),
};

#if MAX_PLAYERS != 4
#error "desc_config_multi elenca 4 interfacce: aggiornalo se cambi MAX_PLAYERS"
#endif
static const uint8_t desc_config_multi[] = {
    TUD_CONFIG_DESCRIPTOR(1, 4, 0, TUD_CONFIG_DESC_LEN + 4 * TUD_HID_DESC_LEN, 0x00, 100),
    HID_DESC(0),
    HID_DESC(1),
    HID_DESC(2),
    HID_DESC(3),
};

const uint8_t *tud_descriptor_configuration_cb(uint8_t index) {
    (void)index;
    return usb_gamepad_count > 1 ? desc_config_multi : desc_config_single;
}

static const char *string_desc[] = {
    (const char[]){ 0x09, 0x04 },   // 0: inglese
    "DIY",                          // 1: produttore
    "Retro Pad Hub",                // 2: prodotto (il nome che vede RetroArch)
    NULL,                           // 3: seriale, dipende dalla modalità
};

static uint16_t desc_str[32];

const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    (void)langid;
    uint8_t chr_count;
    if (index == 0) {
        memcpy(&desc_str[1], string_desc[0], 2);
        chr_count = 1;
    } else {
        if (index >= sizeof(string_desc) / sizeof(string_desc[0])) return NULL;
        const char *str = string_desc[index];
        if (index == 3) str = usb_gamepad_count > 1 ? "MULTI4" : "SINGLE";
        chr_count = (uint8_t)strlen(str);
        if (chr_count > 31) chr_count = 31;
        for (uint8_t i = 0; i < chr_count; i++) desc_str[1 + i] = str[i];
    }
    desc_str[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (2 * chr_count + 2));
    return desc_str;
}

// Callback HID obbligatori (non usati)
uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id,
                               hid_report_type_t report_type, uint8_t *buffer, uint16_t reqlen) {
    (void)instance; (void)report_id; (void)report_type; (void)buffer; (void)reqlen;
    return 0;
}

void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id,
                           hid_report_type_t report_type, const uint8_t *buffer, uint16_t bufsize) {
    (void)instance; (void)report_id; (void)report_type; (void)buffer; (void)bufsize;
}
