// Retro Pad Hub - main: hot-plug, modalità singola/multiplayer, manopola, LED, USB
//
// MODALITÀ SINGOLA (interruttore aperto): un gamepad USB, un pad alla volta
//  - colleghi un pad            -> diventa subito il pad attivo
//  - giri la manopola           -> passa al pad COLLEGATO successivo/precedente
//  - stacchi il pad attivo      -> torna all'ultimo pad inserito ancora collegato
//  LED: bianco = attivo, bianco tenue = collegato in attesa, spento = porta vuota
//
// MODALITÀ MULTIPLAYER (interruttore chiuso): MAX_PLAYERS gamepad USB
//  - ogni pad collegato prende il primo posto giocatore libero (G1, G2, ...)
//  - stacchi un pad             -> il suo posto si libera, gli altri NON cambiano
//  - giri la manopola           -> scegli quale pad è il Giocatore 1
//                                  (si scambia di posto con il G1 attuale)
//  - pad in più oltre MAX_PLAYERS restano in attesa e subentrano al primo posto libero
//  LED: colore del giocatore (G1 rosso, G2 blu, G3 verde, G4 giallo),
//       bianco tenue = in attesa, spento = porta vuota
//
// In entrambe: click sulla manopola = reinizializza i pad in uso.
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "hardware/sync.h"
#include "tusb.h"
#include "config.h"
#include "pads.h"
#include "usb_gamepads.h"

// ======================= Encoder (su interrupt) ===========================
static volatile int32_t enc_count = 0;
static volatile uint8_t enc_state = 0;

// Tabella di decodifica in quadratura: robusta ai rimbalzi
static const int8_t QDEC[16] = { 0,-1, 1, 0,  1, 0, 0,-1,  -1, 0, 0, 1,  0, 1,-1, 0 };

static void enc_irq(uint gpio, uint32_t events) {
    (void)gpio; (void)events;
    uint8_t ab = (uint8_t)((gpio_get(PIN_ENC_A) << 1) | gpio_get(PIN_ENC_B));
    enc_state = (uint8_t)(((enc_state << 2) | ab) & 0x0F);
    enc_count += QDEC[enc_state];
}

static void inputs_init(void) {
    const uint pins[] = { PIN_ENC_A, PIN_ENC_B, PIN_ENC_SW, PIN_MODE_SW };
    for (int i = 0; i < 4; i++) {
        gpio_init(pins[i]);
        gpio_set_dir(pins[i], GPIO_IN);
        gpio_pull_up(pins[i]);
    }
    enc_state = (uint8_t)((gpio_get(PIN_ENC_A) << 1) | gpio_get(PIN_ENC_B));
    gpio_set_irq_enabled_with_callback(PIN_ENC_A, GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL, true, enc_irq);
    gpio_set_irq_enabled(PIN_ENC_B, GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL, true);
}

// Scatti percorsi dall'ultima chiamata (+ orario, - antiorario)
static int encoder_take_detents(void) {
    uint32_t irq = save_and_disable_interrupts();
    int32_t c = enc_count;
    int d = c / ENC_STEPS_PER_DETENT;
    enc_count = c - d * ENC_STEPS_PER_DETENT;
    restore_interrupts(irq);
    return d;
}

static uint32_t now_ms(void) { return to_ms_since_boot(get_absolute_time()); }

// true una volta per ogni click (con antirimbalzo)
static bool button_clicked(void) {
    static bool was_down = false;
    static uint32_t last_change = 0;
    bool down = !gpio_get(PIN_ENC_SW);
    if (down != was_down && now_ms() - last_change > 20) {
        last_change = now_ms();
        was_down = down;
        return down;
    }
    return false;
}

// Interruttore modalità con antirimbalzo: ritorna la posizione stabile
static bool mode_switch_multi(void) {
    static bool stable = false, last = false;
    static uint32_t since = 0;
    bool raw = !gpio_get(PIN_MODE_SW);          // chiuso a GND = multiplayer
    if (raw != last) { last = raw; since = now_ms(); }
    else if (raw != stable && now_ms() - since > 50) stable = raw;
    return stable;
}

// ============================ Porte =======================================
typedef struct {
    bool present;
    uint8_t ok_streak;      // letture riuscite di fila mentre "assente"
    uint8_t fail_streak;    // letture fallite di fila mentre "presente"
    uint32_t inserted_seq;  // quando è stato inserito (più alto = più recente)
} port_info_t;

static port_info_t ports[PORT_COUNT];
static uint32_t insert_counter = 0;

static void port_reset(port_t p) {
    switch (p) {
        case PORT_N64_1: n64_reset(0); break;
        case PORT_N64_2: n64_reset(1); break;
        case PORT_GC1:   gc_reset(0);  break;
        case PORT_GC2:   gc_reset(1);  break;
        case PORT_PS1:   psx_reset(0); break;
        case PORT_PS2:   psx_reset(1); break;
        default: break;      // NES/SNES non hanno stato
    }
}

static bool port_read(port_t p, pad_state_t *s) {
    switch (p) {
        case PORT_NES1:  return nes_read(0, s);
        case PORT_NES2:  return nes_read(1, s);
        case PORT_SNES1: return snes_read(0, s);
        case PORT_SNES2: return snes_read(1, s);
        case PORT_N64_1: return n64_read(0, s);
        case PORT_N64_2: return n64_read(1, s);
        case PORT_GC1:   return gc_read(0, s);
        case PORT_GC2:   return gc_read(1, s);
        case PORT_PS1:   return psx_read(0, s);
        case PORT_PS2:   return psx_read(1, s);
        default: pad_state_clear(s); return false;
    }
}

enum { EV_NONE, EV_INSERTED, EV_REMOVED };

// Aggiorna lo stato di presenza con antirimbalzo e segnala inserimento/rimozione
static int update_presence(port_t p, bool ok) {
    port_info_t *pi = &ports[p];
    if (ok) {
        pi->fail_streak = 0;
        if (!pi->present && ++pi->ok_streak >= PRESENT_AFTER) {
            pi->present = true;
            pi->ok_streak = 0;
            pi->inserted_seq = ++insert_counter;
            return EV_INSERTED;
        }
    } else {
        pi->ok_streak = 0;
        if (pi->present && ++pi->fail_streak >= ABSENT_AFTER) {
            pi->present = false;
            pi->fail_streak = 0;
            port_reset(p);
            return EV_REMOVED;
        }
    }
    return EV_NONE;
}

// Pad collegato inserito più di recente, -1 se nessuno
static int most_recent_present(void) {
    int best = -1;
    for (int p = 0; p < PORT_COUNT; p++)
        if (ports[p].present && (best < 0 || ports[p].inserted_seq > ports[best].inserted_seq))
            best = p;
    return best;
}

// Prossimo pad collegato nella direzione dir (+1/-1); se nessun altro, resta
static int next_present(int from, int dir) {
    if (from < 0) return most_recent_present();
    for (int i = 1; i < PORT_COUNT; i++) {
        int p = ((from + dir * i) % PORT_COUNT + PORT_COUNT) % PORT_COUNT;
        if (ports[p].present) return p;
    }
    return from;
}

// ============================ Report USB ==================================
static uint8_t to_hat(uint32_t b) {
    bool u = b & BTN_UP, d = b & BTN_DOWN, l = b & BTN_LEFT, r = b & BTN_RIGHT;
    if (u && r) return GAMEPAD_HAT_UP_RIGHT;
    if (u && l) return GAMEPAD_HAT_UP_LEFT;
    if (d && r) return GAMEPAD_HAT_DOWN_RIGHT;
    if (d && l) return GAMEPAD_HAT_DOWN_LEFT;
    if (u) return GAMEPAD_HAT_UP;
    if (d) return GAMEPAD_HAT_DOWN;
    if (l) return GAMEPAD_HAT_LEFT;
    if (r) return GAMEPAD_HAT_RIGHT;
    return GAMEPAD_HAT_CENTERED;
}

static uint32_t hotkey_since[MAX_PLAYERS];

// Hotkey "menu RetroArch" anche per pad senza tasti extra:
// Select+Start oppure Start+L+R tenuti 1 s -> BTN_HOME
static void apply_hotkey(int slot, pad_state_t *s) {
    bool combo = ((s->buttons & (BTN_SELECT | BTN_START)) == (BTN_SELECT | BTN_START)) ||
                 ((s->buttons & (BTN_START | BTN_L1 | BTN_R1)) == (BTN_START | BTN_L1 | BTN_R1));
    if (!combo) { hotkey_since[slot] = 0; return; }
    if (hotkey_since[slot] == 0) hotkey_since[slot] = now_ms() | 1;
    if (now_ms() - hotkey_since[slot] > 1000) s->buttons = BTN_HOME;
}

static hid_gamepad_report_t last_report[MAX_PLAYERS];
static uint32_t last_report_ms[MAX_PLAYERS];
static bool report_dirty[MAX_PLAYERS];   // forza il prossimo invio

static void send_report(int slot, const pad_state_t *s) {
    if (!tud_hid_n_ready((uint8_t)slot)) return;

    hid_gamepad_report_t r = {
        .x = s->lx, .y = s->ly,
        .z = s->rx, .rz = s->ry,
        .rx = (int8_t)(s->lt >> 1),     // grilletti: 0 (rilasciato) .. 127
        .ry = (int8_t)(s->rt >> 1),
        .hat = to_hat(s->buttons),
        .buttons = s->buttons & 0xFFFF,
    };
    // Invia solo se cambia qualcosa (o ogni 100 ms come "keep-alive")
    if (!report_dirty[slot] && memcmp(&r, &last_report[slot], sizeof r) == 0 &&
        now_ms() - last_report_ms[slot] < 100) return;
    tud_hid_n_report((uint8_t)slot, 0, &r, sizeof r);
    last_report[slot] = r;
    last_report_ms[slot] = now_ms();
    report_dirty[slot] = false;
}

static void send_neutral(int slot) {
    pad_state_t n;
    pad_state_clear(&n);
    report_dirty[slot] = true;      // se l'USB è occupato, riprova al prossimo giro
    send_report(slot, &n);
}

// ===================== Posti giocatore (slot USB) =========================
static bool multi = false;
static int slot_of[PORT_COUNT];         // porta -> slot (-1 = nessuno)
static int port_in_slot[MAX_PLAYERS];   // slot -> porta (-1 = vuoto)

static int nslots(void) { return multi ? MAX_PLAYERS : 1; }

static void unassign(int p) {
    int s = slot_of[p];
    if (s < 0) return;
    slot_of[p] = -1;
    port_in_slot[s] = -1;
    hotkey_since[s] = 0;
    send_neutral(s);                    // rilascia i tasti di quel giocatore
}

static void assign(int p, int s) {
    if (port_in_slot[s] == p) return;
    if (port_in_slot[s] >= 0) unassign(port_in_slot[s]);
    unassign(p);
    slot_of[p] = s;
    port_in_slot[s] = p;
}

static void swap_slots(int a, int b) {
    int pa = port_in_slot[a], pb = port_in_slot[b];
    port_in_slot[a] = pb; port_in_slot[b] = pa;
    if (pa >= 0) slot_of[pa] = b;
    if (pb >= 0) slot_of[pb] = a;
    hotkey_since[a] = hotkey_since[b] = 0;
    send_neutral(a);
    send_neutral(b);
}

// Multiplayer: i pad collegati senza posto (dal più vecchio) prendono i posti liberi
static void fill_free_slots(void) {
    for (int s = 0; s < nslots(); s++) {
        if (port_in_slot[s] >= 0) continue;
        int best = -1;
        for (int p = 0; p < PORT_COUNT; p++)
            if (ports[p].present && slot_of[p] < 0 &&
                (best < 0 || ports[p].inserted_seq < ports[best].inserted_seq))
                best = p;
        if (best < 0) return;
        assign(best, s);
    }
}

// Singola: il pad p (o nessuno se -1) diventa l'unico attivo
static void set_active(int p) {
    if (p < 0) { if (port_in_slot[0] >= 0) unassign(port_in_slot[0]); }
    else assign(p, 0);
}

static void on_inserted(int p) {
    if (multi) fill_free_slots();
    else set_active(p);                         // nuovo pad = attivo
}

static void on_removed(int p) {
    bool was_active = slot_of[p] == 0;
    unassign(p);
    if (multi) fill_free_slots();               // un pad in attesa subentra
    else if (was_active) set_active(most_recent_present());   // torna all'ultimo inserito
}

static void on_knob(int dir) {
    int cur = port_in_slot[0];
    int target = next_present(cur, dir);
    if (target < 0 || target == cur) return;
    if (!multi) { set_active(target); return; }
    // Multiplayer: target diventa Giocatore 1, il vecchio G1 prende il suo posto
    if (slot_of[target] >= 0) swap_slots(0, slot_of[target]);
    else assign(target, 0);                     // target era in attesa
}

// Cambio modalità: il PC vede staccarsi e riattaccarsi il dispositivo
static void set_mode(bool m) {
    int p1 = port_in_slot[0];
    tud_disconnect();
    busy_wait_ms(100);                          // il PC deve accorgersi dello stacco

    for (int p = 0; p < PORT_COUNT; p++) slot_of[p] = -1;
    for (int s = 0; s < MAX_PLAYERS; s++) {
        port_in_slot[s] = -1;
        hotkey_since[s] = 0;
        report_dirty[s] = true;
    }
    multi = m;
    usb_gamepad_count = m ? MAX_PLAYERS : 1;

    if (p1 < 0) p1 = most_recent_present();
    if (p1 >= 0) assign(p1, 0);                 // il G1 / pad attivo resta lui
    if (multi) fill_free_slots();
    tud_connect();
}

// Quale porta SENZA posto controllare ora: prima quelle "in bilico"
// (stanno per essere confermate inserite o staccate), poi a rotazione.
static int pick_scan_port(void) {
    static int rr = 0;
    for (int p = 0; p < PORT_COUNT; p++)
        if (slot_of[p] < 0 && (ports[p].ok_streak || ports[p].fail_streak)) return p;
    for (int i = 0; i < PORT_COUNT; i++) {
        rr = (rr + 1) % PORT_COUNT;
        if (slot_of[rr] < 0) return rr;
    }
    return -1;
}

// ============================ LED ========================================
static void set_rgb(uint8_t out[3], uint8_t r, uint8_t g, uint8_t b, int pct) {
    out[0] = (uint8_t)(r * LED_BRIGHTNESS * pct / (255 * 100));
    out[1] = (uint8_t)(g * LED_BRIGHTNESS * pct / (255 * 100));
    out[2] = (uint8_t)(b * LED_BRIGHTNESS * pct / (255 * 100));
}

static void leds_update(void) {
    static const uint8_t player_rgb[MAX_PLAYERS][3] = {
        { COLOR_PLAYER1 }, { COLOR_PLAYER2 }, { COLOR_PLAYER3 }, { COLOR_PLAYER4 },
    };
    static const uint8_t single_rgb[3]  = { COLOR_SINGLE_ACTIVE };
    static const uint8_t waiting_rgb[3] = { COLOR_WAITING };
    uint8_t rgb[PORT_COUNT][3];

    for (int p = 0; p < PORT_COUNT; p++) {
        int s = slot_of[p];
        const uint8_t *c;
        int pct = 100;
        if (s >= 0)                c = multi ? player_rgb[s] : single_rgb;
        else if (ports[p].present) { c = waiting_rgb; pct = LED_STANDBY_PCT; }
        else                       { c = waiting_rgb; pct = 0; }
        set_rgb(rgb[p], c[0], c[1], c[2], pct);
    }
    leds_show(rgb, PORT_COUNT);
}

// =============================== main =====================================
int main(void) {
    for (int p = 0; p < PORT_COUNT; p++) slot_of[p] = -1;
    for (int s = 0; s < MAX_PLAYERS; s++) port_in_slot[s] = -1;

    leds_init();
    inputs_init();
    snes_init();
    joybus_init();
    psx_init();

    // La modalità iniziale va decisa PRIMA di presentarsi al PC
    busy_wait_ms(60);
    while (mode_switch_multi() != !gpio_get(PIN_MODE_SW)) busy_wait_ms(5);
    multi = mode_switch_multi();
    usb_gamepad_count = multi ? MAX_PLAYERS : 1;
    tusb_init();

    pad_state_t state, scratch;
    uint64_t next_poll = 0;
    uint32_t next_scan = 0, next_led = 0;

    while (true) {
        tud_task();

        bool want_multi = mode_switch_multi();
        if (want_multi != multi) set_mode(want_multi);

        // --- Manopola ---
        int d = encoder_take_detents();
        while (d > 0) { on_knob(+1); d--; }
        while (d < 0) { on_knob(-1); d++; }
        if (button_clicked())
            for (int s = 0; s < nslots(); s++)
                if (port_in_slot[s] >= 0) port_reset((port_t)port_in_slot[s]);

        uint64_t now_us = time_us_64();
        if (now_us >= next_poll) {
            next_poll = now_us + POLL_INTERVAL_US;

            // --- Pad con un posto giocatore: lettura a ogni giro (1 kHz) ---
            for (int s = 0; s < nslots(); s++) {
                int p = port_in_slot[s];
                if (p < 0) {
                    pad_state_clear(&state);
                    send_report(s, &state);
                    continue;
                }
                bool ok = port_read((port_t)p, &state);
                if (ok) {
                    apply_hotkey(s, &state);
                    send_report(s, &state);
                }
                if (update_presence((port_t)p, ok) == EV_REMOVED) on_removed(p);
            }

            // --- Una porta senza posto per volta: rileva inserimenti/rimozioni.
            // Subito dopo le letture attive, così non ne ritarda nessuna.
            if (now_ms() >= next_scan) {
                next_scan = now_ms() + SCAN_SLOT_MS;
                int p = pick_scan_port();
                if (p >= 0) {
                    int ev = update_presence((port_t)p, port_read((port_t)p, &scratch));
                    if (ev == EV_INSERTED) on_inserted(p);
                    else if (ev == EV_REMOVED) on_removed(p);
                }
            }
        }

        if (now_ms() >= next_led) {             // 50 aggiornamenti al secondo
            next_led = now_ms() + 20;
            leds_update();
        }
    }
}
