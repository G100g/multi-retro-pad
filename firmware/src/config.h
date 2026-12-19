// Retro Pad Hub - assegnazione pin e costanti
#pragma once

// ---------------- NES ×2 / SNES ×2 (bus condiviso CLK + LATCH) ------------
// Le 4 porte ricevono gli stessi CLK e LATCH e hanno ognuna il suo DATA:
// una sola lettura legge tutti e 4 i pad nello stesso istante.
#define PIN_SNES_CLK     0   // uscita, verso CLK di tutte e 4 le porte
#define PIN_SNES_LATCH   1   // uscita, verso LATCH di tutte e 4 le porte
#define PIN_NES1_DATA    2   // ingressi, pull-down interno
#define PIN_NES2_DATA    3
#define PIN_SNES1_DATA   4
#define PIN_SNES2_DATA   5

// ---------------- Joybus: N64 ×2 / GameCube ×2 -----------------------------
// Bidirezionali open-drain, pull-up esterno 1k -> 3V3 su ognuno.
// Una macchina PIO (pio0, SM 0..3) per porta.
#define PIN_N64_1_DATA   6
#define PIN_N64_2_DATA   7
#define PIN_GC1_DATA     8
#define PIN_GC2_DATA     9

// ---------------- PlayStation ×2 (bus condiviso, ATT separati) ------------
#define PIN_PSX_CLK     10   // uscita
#define PIN_PSX_CMD     11   // uscita
#define PIN_PSX_DATA    12   // ingresso, pull-up esterno 1k -> 3V3
#define PIN_PSX_ATT1    13   // uscita, porta PS 1
#define PIN_PSX_ATT2    14   // uscita, porta PS 2
// ACK non serve: il firmware usa pause fisse tra i byte. Pin 9 dei connettori
// PlayStation lasciato scollegato.

// ---------------- Manopola (encoder rotativo KY-040 o nudo) -------------
#define PIN_ENC_A       15
#define PIN_ENC_B       16   // se la manopola va al contrario, scambia A e B
#define PIN_ENC_SW      17   // opzionale: click = reinizializza i pad in uso

// ---------------- Interruttore modalità ----------------
// Aperto (o non montato) = un pad alla volta; chiuso verso GND = multiplayer
#define PIN_MODE_SW     18

// Gamepad USB in modalità multiplayer (se lo cambi, aggiorna usb_descriptors.c)
#define MAX_PLAYERS     4

// ---------------- LED WS2812 (uno sopra ogni connettore, in catena) -------
// Ordine nella catena = ordine delle porte in port_t. Pilotati da pio1.
#define PIN_LED_DATA    19

// Luminosità massima (0..255). Bassa di proposito: i WS2812 al massimo
// abbagliano e consumano fino a 60 mA l'uno.
#define LED_BRIGHTNESS  48
// Luminosità dei pad collegati in attesa, in percentuale della massima
#define LED_STANDBY_PCT 15

// Colori (R, G, B) prima della riduzione di luminosità
#define COLOR_SINGLE_ACTIVE 255, 255, 255   // modalità singola: bianco
#define COLOR_WAITING       255, 255, 255   // in attesa: bianco tenue
#define COLOR_PLAYER1       255,   0,   0   // G1 rosso
#define COLOR_PLAYER2         0,  60, 255   // G2 blu
#define COLOR_PLAYER3         0, 255,   0   // G3 verde
#define COLOR_PLAYER4       255, 180,   0   // G4 giallo

// Ogni quanti step dell'encoder si cambia porta (KY-040 = 4 transizioni/scatto)
#define ENC_STEPS_PER_DETENT 4

// Lettura dei pad in uso (us). 1000 = 1 kHz, come il polling USB.
#define POLL_INTERVAL_US 1000

// Ogni quanto si controlla UNA porta senza giocatore (ms): con 10 porte,
// ognuna viene ricontrollata ogni ~9*SCAN_SLOT_MS ms (~70 ms).
#define SCAN_SLOT_MS     8

// Antirimbalzo dell'inserimento: letture OK di fila per dire "inserito",
// letture fallite di fila per dire "staccato"
#define PRESENT_AFTER    3
#define ABSENT_AFTER     5

// Ordine = ordine fisico sul pannello = ordine dei LED nella catena
typedef enum {
    PORT_NES1 = 0,
    PORT_NES2,
    PORT_SNES1,
    PORT_SNES2,
    PORT_N64_1,
    PORT_N64_2,
    PORT_GC1,
    PORT_GC2,
    PORT_PS1,
    PORT_PS2,
    PORT_COUNT
} port_t;
