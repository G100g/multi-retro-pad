// NES ×2 e SNES ×2: shift register 4021 (CD4021 funziona benissimo a 3.3V)
//
// Protocollo: impulso LATCH 12us, poi 8 (NES) o 16 (SNES) colpi di CLK.
// DATA è attivo basso (0 = premuto). CLK a riposo alto.
//
// Le 4 porte condividono CLK e LATCH: con UNA sequenza da 16 colpi
// campioniamo i 4 DATA insieme. Il risultato resta valido per qualche
// centinaio di us, così le letture delle 4 porte nello stesso giro del
// main costano una sola sequenza (~0.2 ms in tutto).
//
// Rilevamento pad: DATA ha il pull-down. Senza pad leggiamo tutti 0 =
// "tutti premuti", compresi Su+Giù e Sx+Dx insieme: impossibile su una
// croce vera, quindi lo interpretiamo come "non collegato".
#include "pico/stdlib.h"
#include "config.h"
#include "pads.h"

static const uint data_pins[4] = {
    PIN_NES1_DATA, PIN_NES2_DATA, PIN_SNES1_DATA, PIN_SNES2_DATA
};

static uint16_t pressed[4];        // 1 = premuto, bit0 = primo bit trasmesso
static uint64_t sampled_at = 0;
#define CACHE_US 300

void snes_init(void) {
    gpio_init(PIN_SNES_CLK);
    gpio_set_dir(PIN_SNES_CLK, GPIO_OUT);
    gpio_put(PIN_SNES_CLK, 1);

    gpio_init(PIN_SNES_LATCH);
    gpio_set_dir(PIN_SNES_LATCH, GPIO_OUT);
    gpio_put(PIN_SNES_LATCH, 0);

    for (int i = 0; i < 4; i++) {
        gpio_init(data_pins[i]);
        gpio_set_dir(data_pins[i], GPIO_IN);
        gpio_pull_down(data_pins[i]);
    }
}

static void sample_all(void) {
    uint64_t now = time_us_64();
    if (sampled_at && now - sampled_at < CACHE_US) return;

    gpio_put(PIN_SNES_LATCH, 1);
    busy_wait_us_32(12);
    gpio_put(PIN_SNES_LATCH, 0);
    busy_wait_us_32(6);

    for (int i = 0; i < 4; i++) pressed[i] = 0;
    for (int bit = 0; bit < 16; bit++) {
        uint32_t all = gpio_get_all();          // i 4 DATA nello stesso istante
        for (int i = 0; i < 4; i++)
            if (!(all & (1u << data_pins[i]))) pressed[i] |= (uint16_t)(1u << bit);
        gpio_put(PIN_SNES_CLK, 0);
        busy_wait_us_32(6);
        gpio_put(PIN_SNES_CLK, 1);
        busy_wait_us_32(6);
    }
    sampled_at = time_us_64();
}

static bool dpad_impossible(uint16_t p) {
    return (p & 0xF0) == 0xF0;     // Su, Giù, Sx e Dx tutti "premuti"
}

bool nes_read(int idx, pad_state_t *out) {
    sample_all();
    // Ordine NES: A, B, Select, Start, Su, Giù, Sx, Dx
    uint16_t p = pressed[idx];
    pad_state_clear(out);
    if (dpad_impossible(p)) return false;

    if (p & 0x01) out->buttons |= BTN_EAST;    // A (a destra)
    if (p & 0x02) out->buttons |= BTN_SOUTH;   // B (a sinistra/basso)
    if (p & 0x04) out->buttons |= BTN_SELECT;
    if (p & 0x08) out->buttons |= BTN_START;
    if (p & 0x10) out->buttons |= BTN_UP;
    if (p & 0x20) out->buttons |= BTN_DOWN;
    if (p & 0x40) out->buttons |= BTN_LEFT;
    if (p & 0x80) out->buttons |= BTN_RIGHT;
    return true;
}

bool snes_read(int idx, pad_state_t *out) {
    sample_all();
    // Ordine SNES: B, Y, Select, Start, Su, Giù, Sx, Dx, A, X, L, R, (4 bit ID)
    uint16_t p = pressed[2 + idx];
    pad_state_clear(out);
    if (dpad_impossible(p)) return false;

    if (p & 0x0001) out->buttons |= BTN_SOUTH;  // B
    if (p & 0x0002) out->buttons |= BTN_WEST;   // Y
    if (p & 0x0004) out->buttons |= BTN_SELECT;
    if (p & 0x0008) out->buttons |= BTN_START;
    if (p & 0x0010) out->buttons |= BTN_UP;
    if (p & 0x0020) out->buttons |= BTN_DOWN;
    if (p & 0x0040) out->buttons |= BTN_LEFT;
    if (p & 0x0080) out->buttons |= BTN_RIGHT;
    if (p & 0x0100) out->buttons |= BTN_EAST;   // A
    if (p & 0x0200) out->buttons |= BTN_NORTH;  // X
    if (p & 0x0400) out->buttons |= BTN_L1;
    if (p & 0x0800) out->buttons |= BTN_R1;
    return true;
}
