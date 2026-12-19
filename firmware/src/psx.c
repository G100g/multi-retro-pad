// PlayStation 1 / 2 (digitale, DualShock, DualShock 2)
//
// Bus tipo SPI, LSB first, modo 3 (CLK a riposo alto, campiona sul fronte
// di salita), ~250 kHz. DATA è open-drain lato pad -> pull-up 1k.
// ACK non viene usato: pause fisse tra i byte (BYTE_GAP_US).
// Le due porte condividono CLK/CMD/DATA e hanno ATT separati: è
// esattamente come fa la console con le sue due porte.
#include "pico/stdlib.h"
#include "config.h"
#include "pads.h"

#define HALF_PERIOD_US 2     // 250 kHz
#define BYTE_GAP_US   16     // pausa tra byte (al posto di aspettare ACK)

static const uint att_pins[2] = { PIN_PSX_ATT1, PIN_PSX_ATT2 };
static bool analog_set[2];

void psx_init(void) {
    const uint outs[] = { PIN_PSX_CLK, PIN_PSX_CMD, PIN_PSX_ATT1, PIN_PSX_ATT2 };
    for (int i = 0; i < 4; i++) {
        gpio_init(outs[i]);
        gpio_set_dir(outs[i], GPIO_OUT);
        gpio_put(outs[i], 1);
    }
    gpio_init(PIN_PSX_DATA);
    gpio_set_dir(PIN_PSX_DATA, GPIO_IN);
    gpio_pull_up(PIN_PSX_DATA);
}

void psx_reset(int port) { analog_set[port] = false; }

static uint8_t xfer_byte(uint8_t cmd) {
    uint8_t in = 0;
    for (int i = 0; i < 8; i++) {
        gpio_put(PIN_PSX_CMD, (cmd >> i) & 1);
        gpio_put(PIN_PSX_CLK, 0);
        busy_wait_us_32(HALF_PERIOD_US);
        gpio_put(PIN_PSX_CLK, 1);
        if (gpio_get(PIN_PSX_DATA)) in |= (1u << i);
        busy_wait_us_32(HALF_PERIOD_US);
    }
    gpio_put(PIN_PSX_CMD, 1);
    busy_wait_us_32(BYTE_GAP_US);
    return in;
}

// Un pacchetto completo con ATT basso. Ritorna il numero di byte letti.
static int packet(int port, const uint8_t *cmd, int len, uint8_t *resp) {
    gpio_put(att_pins[port], 0);
    busy_wait_us_32(20);
    for (int i = 0; i < len; i++)
        resp[i] = xfer_byte(cmd ? cmd[i] : 0x00);
    gpio_put(att_pins[port], 1);
    busy_wait_us_32(40);
    return len;
}

// Mette il DualShock in modalità analogica e la blocca (tasto ANALOG ignorato)
static void force_analog(int port) {
    uint8_t r[9];
    static const uint8_t poll[]   = { 0x01, 0x42, 0, 0, 0 };
    static const uint8_t enter[]  = { 0x01, 0x43, 0, 0x01, 0 };
    static const uint8_t analog[] = { 0x01, 0x44, 0, 0x01, 0x03, 0, 0, 0, 0 };
    static const uint8_t leave[]  = { 0x01, 0x43, 0, 0x00, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A };
    packet(port, poll, sizeof poll, r);
    packet(port, enter, sizeof enter, r);
    packet(port, analog, sizeof analog, r);
    packet(port, leave, sizeof leave, r);
}

static inline int8_t to_signed(uint8_t v) {   // 0..255 (128 = centro) -> -127..127
    int s = (int)v - 128;
    return (int8_t)(s < -127 ? -127 : s);
}

bool psx_read(int port, pad_state_t *out) {
    pad_state_clear(out);

    static const uint8_t poll[9] = { 0x01, 0x42, 0, 0, 0, 0, 0, 0, 0 };
    uint8_t r[9];
    packet(port, poll, sizeof poll, r);

    // r[1] = ID: 0x41 digitale, 0x73 analogico, 0x79 DS2 pressione; r[2] = 0x5A
    // Porta vuota: DATA resta alto (pull-up) -> 0xFF. Controllo veloce (~0.4 ms).
    if (r[2] != 0x5A) { analog_set[port] = false; return false; }

    if (!analog_set[port]) {
        // Solo a pad presente: lo mette in analogico (un pad digitale PS1
        // ignora questi comandi). Lo stato analogico arriva dalla lettura dopo.
        force_analog(port);
        analog_set[port] = true;
    }

    uint16_t b = (uint16_t)~(r[3] | (r[4] << 8));   // 1 = premuto
    if (b & 0x0001) out->buttons |= BTN_SELECT;
    if (b & 0x0002) out->buttons |= BTN_L3;
    if (b & 0x0004) out->buttons |= BTN_R3;
    if (b & 0x0008) out->buttons |= BTN_START;
    if (b & 0x0010) out->buttons |= BTN_UP;
    if (b & 0x0020) out->buttons |= BTN_RIGHT;
    if (b & 0x0040) out->buttons |= BTN_DOWN;
    if (b & 0x0080) out->buttons |= BTN_LEFT;
    if (b & 0x0100) out->buttons |= BTN_L2;
    if (b & 0x0200) out->buttons |= BTN_R2;
    if (b & 0x0400) out->buttons |= BTN_L1;
    if (b & 0x0800) out->buttons |= BTN_R1;
    if (b & 0x1000) out->buttons |= BTN_NORTH;  // Triangolo
    if (b & 0x2000) out->buttons |= BTN_EAST;   // Cerchio
    if (b & 0x4000) out->buttons |= BTN_SOUTH;  // Croce
    if (b & 0x8000) out->buttons |= BTN_WEST;   // Quadrato

    if ((r[1] & 0xF0) == 0x70) {                 // modalità analogica
        out->rx = to_signed(r[5]);
        out->ry = to_signed(r[6]);
        out->lx = to_signed(r[7]);
        out->ly = to_signed(r[8]);
    }
    // Grilletti digitali anche come assi, così L2/R2 funzionano ovunque
    out->lt = (b & 0x0100) ? 255 : 0;
    out->rt = (b & 0x0200) ? 255 : 0;
    return true;
}
