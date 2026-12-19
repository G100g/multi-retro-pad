// N64 ×2 e GameCube ×2 via PIO (stesso protocollo "Joybus", comandi diversi)
// Una macchina a stati di pio0 per porta: SM0/1 = N64 1/2, SM2/3 = GC 1/2.
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/pio.h"
#include "config.h"
#include "pads.h"
#include "joybus.pio.h"

#define jb_pio pio0
static uint jb_offset;
#define SM_N64(i) ((uint)(i))
#define SM_GC(i)  ((uint)(2 + (i)))

void joybus_init(void) {
    jb_offset = pio_add_program(jb_pio, &joybus_program);
    joybus_program_init(jb_pio, SM_N64(0), jb_offset, PIN_N64_1_DATA);
    joybus_program_init(jb_pio, SM_N64(1), jb_offset, PIN_N64_2_DATA);
    joybus_program_init(jb_pio, SM_GC(0),  jb_offset, PIN_GC1_DATA);
    joybus_program_init(jb_pio, SM_GC(1),  jb_offset, PIN_GC2_DATA);
}

// Riporta la SM all'inizio, linea rilasciata, FIFO vuote
static void sm_restart(uint sm) {
    pio_sm_set_enabled(jb_pio, sm, false);
    pio_sm_clear_fifos(jb_pio, sm);
    pio_sm_restart(jb_pio, sm);
    pio_sm_exec(jb_pio, sm, pio_encode_set(pio_pindirs, 0));
    pio_sm_exec(jb_pio, sm, pio_encode_jmp(jb_offset + joybus_offset_start));
    pio_sm_set_enabled(jb_pio, sm, true);
}

// Invia tx_len byte e ne riceve rx_len. Ritorna false su timeout (pad assente).
static bool transfer(uint sm, const uint8_t *tx, int tx_len, uint8_t *rx, int rx_len) {
    sm_restart(sm);

    // Tutte le parole stanno nella FIFO TX (4 parole, max 3 byte di comando)
    pio_sm_put(jb_pio, sm, (uint32_t)(tx_len * 8 - 1));
    for (int i = 0; i < tx_len; i++)
        pio_sm_put(jb_pio, sm, (uint32_t)(uint8_t)~tx[i] << 24);

    // Tempo massimo: comando + risposta (4 us/bit) + margine
    uint32_t timeout_us = (uint32_t)(tx_len + rx_len) * 32 + 200;
    absolute_time_t deadline = make_timeout_time_us(timeout_us);

    for (int i = 0; i < rx_len; i++) {
        while (pio_sm_is_rx_fifo_empty(jb_pio, sm)) {
            if (time_reached(deadline)) {
                sm_restart(sm);
                return false;
            }
        }
        rx[i] = (uint8_t)pio_sm_get(jb_pio, sm);
    }
    busy_wait_us_32(10);   // lascia finire lo stop bit del pad
    sm_restart(sm);
    return true;
}

static inline int8_t clamp8(int v) {
    if (v > 127) return 127;
    if (v < -127) return -127;
    return (int8_t)v;
}

// ============================== N64 ==============================
static bool n64_ready[2];

void n64_reset(int idx) { n64_ready[idx] = false; }

bool n64_read(int idx, pad_state_t *out) {
    pad_state_clear(out);
    uint8_t r[4];

    if (!n64_ready[idx]) {
        const uint8_t info = 0x00;          // "chi sei?" -> 3 byte
        if (!transfer(SM_N64(idx), &info, 1, r, 3)) return false;
        // Risposta tipica 0x05 0x00 0x01/0x02 (0x01 = Controller Pak inserito)
        n64_ready[idx] = true;
        busy_wait_us_32(100);
    }

    const uint8_t poll = 0x01;
    if (!transfer(SM_N64(idx), &poll, 1, r, 4)) { n64_ready[idx] = false; return false; }

    // r0: A B Z Start Su Giù Sx Dx   r1: Rst 0 L R C-Su C-Giù C-Sx C-Dx
    if (r[0] & 0x80) out->buttons |= BTN_SOUTH;   // A
    if (r[0] & 0x40) out->buttons |= BTN_WEST;    // B
    if (r[0] & 0x20) out->buttons |= BTN_L2;      // Z
    if (r[0] & 0x10) out->buttons |= BTN_START;
    if (r[0] & 0x08) out->buttons |= BTN_UP;
    if (r[0] & 0x04) out->buttons |= BTN_DOWN;
    if (r[0] & 0x02) out->buttons |= BTN_LEFT;
    if (r[0] & 0x01) out->buttons |= BTN_RIGHT;
    if (r[1] & 0x20) out->buttons |= BTN_L1;
    if (r[1] & 0x10) out->buttons |= BTN_R1;

    // Stick N64: circa ±80 -> scalato a ±127. Y N64: su = positivo -> invertito.
    out->lx = clamp8((int8_t)r[2] * 127 / 80);
    out->ly = clamp8(-(int)(int8_t)r[3] * 127 / 80);

    // Tasti C -> stick destro (default di Mupen64Plus-Next)
    if (r[1] & 0x08) out->ry = -127;   // C-Su
    if (r[1] & 0x04) out->ry =  127;   // C-Giù
    if (r[1] & 0x02) out->rx = -127;   // C-Sx
    if (r[1] & 0x01) out->rx =  127;   // C-Dx
    return true;
}

// ============================ GameCube ============================
static bool gc_ready[2];
static uint8_t gc_origin[2][4];   // centro degli stick, letto al collegamento

void gc_reset(int idx) { gc_ready[idx] = false; }

bool gc_read(int idx, pad_state_t *out) {
    const uint8_t *o = gc_origin[idx];
    pad_state_clear(out);
    uint8_t r[10];

    if (!gc_ready[idx]) {
        const uint8_t info = 0x00;
        if (!transfer(SM_GC(idx), &info, 1, r, 3)) return false;
        // Risposta tipica 0x09 0x00 0x03 (pad cablato); WaveBird e cloni
        // usano altri ID: su questa porta basta che qualcosa risponda.
        busy_wait_us_32(100);

        // Origine/calibrazione degli stick (comando 0x41 -> 10 byte)
        const uint8_t origin = 0x41;
        if (!transfer(SM_GC(idx), &origin, 1, r, 10)) return false;
        memcpy(gc_origin[idx], &r[2], 4);
        gc_ready[idx] = true;
        busy_wait_us_32(100);
    }

    const uint8_t poll[3] = { 0x40, 0x03, 0x00 };  // ultimo byte: rumble off
    if (!transfer(SM_GC(idx), poll, 3, r, 8)) { gc_ready[idx] = false; return false; }

    // r0: 0 0 0 Start Y X B A      r1: 1 L R Z Su Giù Dx Sx
    if (r[0] & 0x01) out->buttons |= BTN_SOUTH;   // A
    if (r[0] & 0x02) out->buttons |= BTN_WEST;    // B
    if (r[0] & 0x04) out->buttons |= BTN_EAST;    // X
    if (r[0] & 0x08) out->buttons |= BTN_NORTH;   // Y
    if (r[0] & 0x10) out->buttons |= BTN_START;
    if (r[1] & 0x40) out->buttons |= BTN_L2;      // L (click digitale)
    if (r[1] & 0x20) out->buttons |= BTN_R2;      // R (click digitale)
    if (r[1] & 0x10) out->buttons |= BTN_R1;      // Z
    if (r[1] & 0x08) out->buttons |= BTN_UP;
    if (r[1] & 0x04) out->buttons |= BTN_DOWN;
    if (r[1] & 0x02) out->buttons |= BTN_RIGHT;
    if (r[1] & 0x01) out->buttons |= BTN_LEFT;

    // Stick: escursione utile ~±100 intorno all'origine. Y GC: su = più alto.
    out->lx = clamp8(((int)r[2] - o[0]) * 127 / 100);
    out->ly = clamp8(-((int)r[3] - o[1]) * 127 / 100);
    out->rx = clamp8(((int)r[4] - o[2]) * 127 / 100);
    out->ry = clamp8(-((int)r[5] - o[3]) * 127 / 100);
    out->lt = r[6];
    out->rt = r[7];
    return true;
}
