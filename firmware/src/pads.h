// Stato "normalizzato" comune a tutti i pad + API dei driver
#pragma once
#include <stdbool.h>
#include <stdint.h>

// Layout canonico stile RetroPad, per POSIZIONE fisica dei tasti frontali:
//            NORTH
//      WEST         EAST
//            SOUTH
// Così un solo profilo RetroArch va bene per tutti i pad.
enum {
    BTN_SOUTH  = 1u << 0,   // SNES B, PS Croce,     GC A, N64 A
    BTN_EAST   = 1u << 1,   // SNES A, PS Cerchio,   GC X
    BTN_WEST   = 1u << 2,   // SNES Y, PS Quadrato,  GC B, N64 B
    BTN_NORTH  = 1u << 3,   // SNES X, PS Triangolo, GC Y
    BTN_L1     = 1u << 4,
    BTN_R1     = 1u << 5,   // GC Z
    BTN_L2     = 1u << 6,   // N64 Z, GC L digitale
    BTN_R2     = 1u << 7,   // GC R digitale
    BTN_SELECT = 1u << 8,
    BTN_START  = 1u << 9,
    BTN_L3     = 1u << 10,
    BTN_R3     = 1u << 11,
    BTN_HOME   = 1u << 12,  // combo Select+Start tenuti 2s (vedi main.c)
    BTN_UP     = 1u << 16,  // D-pad: convertiti in "hat" nel report USB
    BTN_DOWN   = 1u << 17,
    BTN_LEFT   = 1u << 18,
    BTN_RIGHT  = 1u << 19,
};

typedef struct {
    uint32_t buttons;       // maschera BTN_*
    int8_t lx, ly;          // stick sinistro  -127..127 (y: giù = positivo, convenzione HID)
    int8_t rx, ry;          // stick destro    -127..127
    uint8_t lt, rt;         // grilletti analogici 0..255
} pad_state_t;

static inline void pad_state_clear(pad_state_t *s) {
    *s = (pad_state_t){0};
}

// --- NES ×2 / SNES ×2 -------------------------------------------------------
// idx = 0 o 1 (prima o seconda porta di quella console)
void snes_init(void);
bool nes_read(int idx, pad_state_t *out);    // false = pad non collegato
bool snes_read(int idx, pad_state_t *out);

// --- N64 ×2 / GameCube ×2 (Joybus su PIO) ----------------------------------
void joybus_init(void);
void n64_reset(int idx);
bool n64_read(int idx, pad_state_t *out);
void gc_reset(int idx);
bool gc_read(int idx, pad_state_t *out);

// --- PlayStation ×2 ---------------------------------------------------------
void psx_init(void);
void psx_reset(int idx);
bool psx_read(int idx, pad_state_t *out);

// --- LED WS2812 -------------------------------------------------------------
void leds_init(void);
// Invia i colori (r,g,b per LED, già scalati) a tutta la catena
void leds_show(const uint8_t rgb[][3], int count);
