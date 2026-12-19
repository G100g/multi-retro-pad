# Retro Pad Hub

Un box con **10 porte per pad retro**, due per console: **NES ×2, SNES ×2,
N64 ×2, GameCube ×2, PlayStation ×2** (PS1 e PS2 usano lo stesso connettore).
Dentro c'è un Raspberry Pi Pico; fuori una manopola e un interruttore. Lasci i
pad sempre collegati e scegli tu come usarli:

- **Singolo**: un pad alla volta, il PC vede un solo gamepad USB.
- **Multiplayer**: fino a 4 pad insieme, il PC vede 4 gamepad USB separati
  (Giocatore 1–4 in RetroArch). Per esempio due pad SNES per giocare in due.

```
 ┌──────────────────────────────────────────────────────────────────────────┐
 │  ●    ●     ●     ●     ●    ●     ●    ●     ●    ●      (LED colorati)  │
 │ NES1 NES2 SNES1 SNES2 N64  N64   GC1  GC2   PS1  PS2                      │
 │                                                                          │
 │   SINGOLO ◯━━ MULTI                                         ( ◉ ) manopola│
 └─────────────────────────────────────┬────────────────────────────────────┘
                                       │ un solo cavo USB verso il PC
```

## Come si usa

### Modalità singola (interruttore su SINGOLO)

| Azione | Risultato |
|---|---|
| Colleghi un pad | Diventa **subito** il pad attivo |
| Colleghi un secondo pad | Diventa attivo lui, il primo va in attesa |
| Giri la manopola | Passa al pad **collegato** successivo/precedente (le porte vuote vengono saltate) |
| Stacchi il pad attivo | Torna da solo all'**ultimo pad inserito** tra quelli ancora collegati |

**LED:** bianco = pad attivo · bianco tenue = collegato in attesa · spento = porta vuota.

### Modalità multiplayer (interruttore su MULTI)

| Azione | Risultato |
|---|---|
| Colleghi un pad | Prende il **primo posto giocatore libero** (G1, G2, G3, G4) |
| Stacchi un pad | Il suo posto si libera; **gli altri giocatori non cambiano** |
| Colleghi un 5° pad (o più) | Resta in attesa e prende il primo posto che si libera |
| Giri la manopola | Scegli quale pad è il **Giocatore 1**: si scambia di posto con il G1 attuale |

**LED:** il colore dice il giocatore: **G1 rosso · G2 blu · G3 verde ·
G4 giallo** · bianco tenue = in attesa · spento = porta vuota.
I colori si cambiano in `config.h`.

### In entrambe le modalità
- **Click sulla manopola**: reinizializza i pad in uso (se uno fa i capricci).
- **Cambiare modalità** si può anche mentre giochi: il PC vede il dispositivo
  staccarsi e riattaccarsi (~0,1 s). Chi era il pad attivo diventa G1, e
  viceversa.
- Senza l'interruttore montato il dispositivo resta in modalità singola.

### Esempio (verificato in simulazione sul PC, con pad finti)
```
collego SNES1            SINGOLA  attivo SNES1                    LED SNES1 bianco
collego SNES2            SINGOLA  attivo SNES2  (SNES1 in attesa)
manopola +1              SINGOLA  attivo SNES1  (SNES2 in attesa)
stacco SNES1             SINGOLA  attivo SNES2
ricollego SNES1          SINGOLA  attivo SNES1  (SNES2 in attesa)
interruttore → MULTI     MULTI    G1=SNES1 G2=SNES2               rosso, blu
collego GC1, poi GC2     MULTI    G1=SNES1 G2=SNES2 G3=GC1 G4=GC2 rosso, blu, verde, giallo
collego PS2 (5° pad)     MULTI    come sopra, PS2 in attesa       PS2 bianco tenue
stacco SNES2             MULTI    G1=SNES1 G2=PS2   G3=GC1 G4=GC2 PS2 diventa blu
manopola +1              MULTI    G1=GC1   G2=PS2   G3=SNES1 G4=GC2
interruttore → SINGOLA   SINGOLA  attivo GC1 (gli altri in attesa)
```

**Hotkey menu RetroArch** (anche su pad senza tasti extra): tieni
*Select+Start* oppure *Start+L+R* per 1 secondo.

---

## 1. Cosa ti serve (BOM)

| Q.tà | Componente | Note |
|---|---|---|
| 1 | Raspberry Pi Pico (RP2040) o Pico 2 (RP2350) | Usa 20 GPIO su 26. Consigliato il Pico classico; con il Pico 2 vedi §2.5 |
| 2+2+2+2+2 | Connettori femmina NES, SNES, N64, GC, PlayStation | Rispetto a prima: **1 NES, 1 SNES, 1 N64, 1 GC in più**. Le PlayStation sono già 2 |
| 10 | LED WS2812B (o SK6812) da 5 mm a foro passante, o su schedina | Indirizzabili: tutti su **un solo pin**, in catena |
| 1 | 74AHCT1G125 (o 74AHCT125) | Porta il segnale dei LED da 3,3 a 5 V (§2.4). Spesso funziona anche senza, ma non è garantito |
| 1 | Resistenza 330 Ω + condensatore 470–1000 µF / 10 V | Sulla linea dati e sull'alimentazione dei LED |
| 10 | Condensatori 100 nF | Uno vicino a ogni LED WS2812 (le schedine ce l'hanno già) |
| 1 | Regolatore 3,3 V da ≥ 600 mA: **AP2112K-3.3** (600 mA) o **AMS1117-3.3** (1 A) | Alimenta i pad: il regolatore del Pico non basta per 10 pad (§2.3) |
| 2 | Condensatori 10 µF ceramici | Ingresso e uscita del regolatore |
| 1 | Encoder rotativo con pulsante (KY-040 o EC11 nudo) + manopola | Deve essere un **encoder** (gira all'infinito), non un commutatore: vedi §6.2. KY-040: pin "+" a **3,3 V**, mai a 5 V (§2.5) |
| 1 | Interruttore a levetta o a slitta (1 via, 2 posizioni) | Singolo / multiplayer. Opzionale: senza, resta in singolo |
| 5 | Resistenze 1 kΩ | Pull-up: N64 ×2, GC ×2, PlayStation DATA |
| - | Millefori o PCB, cavetti, scatola (stampata 3D o di recupero) | |
| (opz.) | ~22 resistenze 100 Ω | In serie sulle linee dati, protezione (§6.3) |
| (solo Pico 2) | 4 resistenze 4,7 kΩ | Pull-down esterni sui DATA di NES/SNES (§2.5) |

Costo indicativo oltre ai connettori: circa 15–20 €.

---

## 2. Schema elettrico

### 2.1 Panoramica

```
  VBUS (5 V dal USB, pin 40) ──┬── regolatore 3,3 V esterno ──► "3V3 PAD"
                               │      (AP2112K / AMS1117)        alimenta tutti i pad
                               ├── LED WS2812 (5 V)              e i pull-up da 1k
                               └── GC pin 1 (rumble, opzionale)
  GND: tutte le masse insieme (Pico, regolatore, LED, connettori)

   ┌─────────┐
   │  PICO   │ GP0  ───────┬──────┬──────┬────── CLK   NES1, NES2, SNES1, SNES2
   │         │ GP1  ───────┴──────┴──────┴────── LATCH NES1, NES2, SNES1, SNES2
   │         │ GP2  ◄──────────────────────────── DATA NES1   ┐
   │         │ GP3  ◄──────────────────────────── DATA NES2   │ pull-down interni
   │         │ GP4  ◄──────────────────────────── DATA SNES1  │
   │         │ GP5  ◄──────────────────────────── DATA SNES2  ┘
   │         │
   │         │ GP6  ◄──┬───────────────────────►─ DATA N64 (1)
   │         │ GP7  ◄──┼───────────────────────►─ DATA N64 (2)
   │         │ GP8  ◄──┼───────────────────────►─ DATA GC1
   │         │ GP9  ◄──┼───────────────────────►─ DATA GC2
   │         │         └─ ognuno con il SUO [1k] verso 3V3 PAD
   │         │
   │         │ GP10 ────────────┬──────────────── CLK  PS1, PS2   ┐ bus condiviso,
   │         │ GP11 ────────────┴──────────────── CMD  PS1, PS2   │ come sulla
   │         │ GP12 ◄──┬────────┬──────────────── DATA PS1, PS2   │ console
   │         │         └─[1k]── 3V3 PAD                           ┘
   │         │ GP13 ───────────────────────────── ATT  PS1
   │         │ GP14 ───────────────────────────── ATT  PS2
   │         │
   │         │ GP15 ◄── encoder A  ┐
   │         │ GP16 ◄── encoder B  ├─ comune encoder a GND (KY-040: "+" a 3,3 V!)
   │         │ GP17 ◄── pulsante   ┘
   │         │ GP18 ◄── interruttore modalità ── GND   (chiuso = MULTI)
   │         │
   │         │ GP19 ──► [74AHCT1G125] ──[330Ω]──► DIN LED1 → LED2 → … → LED10
   │         │                                    (ordine: NES1, NES2, SNES1,
   └─────────┘                                     SNES2, N64, N64, GC1, GC2, PS1, PS2)
   Liberi per il futuro: GP20, GP21, GP22, GP26–28 (ADC)
```

### 2.2 Piedinatura dei connettori

**Attenzione:** la numerazione dei pin cambia a seconda che guardi la presa o
la spina, e i connettori di ricambio non sono sempre uguali agli originali.
**Prima di saldare, verifica ogni pin col multimetro** usando un cavo di un pad
(continuità tra contatto e filo, colori annotati).

Le due porte di ogni console sono cablate uguali, cambia solo il pin del Pico
indicato come "porta 1 / porta 2".

| Connettore | Pin | Segnale | Collegare a |
|---|---|---|---|
| **NES** (7 pin) | 1 | GND | GND |
| | 2 | CLK | GP0 (entrambe) |
| | 3 | LATCH | GP1 (entrambe) |
| | 4 | DATA | GP2 / GP3 |
| | 5, 6 | n.c. | — |
| | 7 | +5 V | **3V3 PAD** (vedi sotto) |
| **SNES** (7 pin, dal lato piatto) | 1 | +5 V | **3V3 PAD** |
| | 2 | CLK | GP0 (entrambe) |
| | 3 | LATCH | GP1 (entrambe) |
| | 4 | DATA | GP4 / GP5 |
| | 5, 6 | n.c. | — |
| | 7 | GND | GND |
| **N64** (3 pin) | GND / DATA / 3,3 V | | GND / GP6 o GP7 (+1k a 3V3 PAD) / 3V3 PAD |
| **GameCube** (7 pin) | 1 | +5 V (rumble) | VBUS (o scollegato) |
| | 2 | DATA | GP8 / GP9 (+1k a 3V3 PAD, uno per porta) |
| | 3, 4 | GND | GND |
| | 5 | n.c. | — |
| | 6 | +3,3 V | 3V3 PAD |
| | 7 | schermo | GND |
| **PlayStation** (9 pin) | 1 | DATA | GP12 (entrambe; **una sola** resistenza 1k a 3V3 PAD) |
| | 2 | CMD | GP11 (entrambe) |
| | 3 | 7,6 V (motori rumble) | lasciare scollegato |
| | 4 | GND | GND |
| | 5 | VCC | 3V3 PAD |
| | 6 | ATT | GP13 / GP14 |
| | 7 | CLK | GP10 (entrambe) |
| | 8 | n.c. | — |
| | 9 | ACK | lasciare scollegato (non serve) |

**Perché NES e SNES a 3,3 V invece di 5 V?** I GPIO del Pico **non tollerano
5 V**. I pad NES/SNES usano un CD4021 (CMOS) che funziona da 3 a 18 V, quindi
alimentandoli a 3,3 V il segnale DATA torna a 3,3 V e non servono traslatori di
livello. Funziona con tutti i pad originali; alcuni cloni economici potrebbero
non farlo (§6.3).

**Perché NES e SNES condividono CLK e LATCH?** Così una sola lettura legge
tutti e 4 i pad nello stesso istante: il firmware campiona i 4 fili DATA
insieme. Costa ~0,2 ms in tutto invece di ~0,2 ms per pad.

**Le due porte PlayStation sono indipendenti?** Sì: condividono i fili come
sulla console vera, ma ognuna ha il suo ATT, e un pad risponde solo quando il
suo ATT è basso.

### 2.3 Alimentazione

Il regolatore a 3,3 V del Pico dà al massimo ~300 mA, e con 10 pad collegati
non basta:

| Pad | Consumo tipico (senza vibrazione) |
|---|---|
| NES / SNES | 1–5 mA |
| N64 | 10–20 mA |
| GameCube | 10–30 mA (WaveBird: di più) |
| DualShock / DualShock 2 | 20–50 mA |
| **Tutti e 10** | **fino a ~220 mA** |

Per questo i pad (e i pull-up da 1k) prendono i 3,3 V da un **regolatore
esterno** alimentato da VBUS, con 10 µF in ingresso e in uscita. Il Pico
continua ad alimentarsi da solo dal suo USB.

**Non collegare insieme l'uscita del regolatore esterno e il pin 3V3 del
Pico**: due regolatori in parallelo non vanno d'accordo. Le masse invece
vanno tutte unite.

Totale dall'USB del PC: Pico ~25 mA + pad ~220 mA + LED ~110 mA (al
massimo, con la luminosità ridotta del firmware) ≈ **360 mA**, sotto i 500 mA
di una porta USB 2.0.

### 2.4 LED WS2812

- Alimentazione a **5 V (VBUS)**, con un condensatore da 470–1000 µF tra 5 V e
  GND all'inizio della catena e 100 nF vicino a ogni LED.
- Il WS2812 alimentato a 5 V vuole un segnale "alto" di almeno ~3,5 V, il
  Pico ne dà 3,3. Molte volte funziona lo stesso, ma per andare sul sicuro
  metti un **74AHCT1G125** alimentato a 5 V tra GP19 e il primo LED.
- Resistenza da **330 Ω** in serie sulla linea dati, vicino al primo LED.
- Catena: DOUT di un LED nel DIN del successivo, nell'ordine dei connettori.
- La luminosità è limitata dal firmware (`LED_BRIGHTNESS` in `config.h`):
  al massimo i WS2812 abbagliano e consumano fino a 60 mA l'uno.

### 2.5 Due attenzioni per non bruciare o confondere il Pico

**Modulo encoder KY-040.** Il modulo ha già le sue resistenze di pull-up,
collegate al pin "+". Se colleghi "+" ai 5 V, sui pin GP15–17 arrivano 5 V e
**puoi danneggiare il Pico**, che regge al massimo 3,3 V. Collega "+" al
**3,3 V del Pico** (pin 36) e "GND" a massa. Con un encoder nudo (EC11) il
problema non c'è: il comune va a GND e bastano i pull-up interni del Pico.

**Se usi un Pico 2 (RP2350).** I primi esemplari del chip RP2350 hanno un
difetto noto (erratum "E9"): le resistenze di pull-down interne non sono
affidabili e il pin può restare "alto" anche senza niente collegato. Il
firmware usa proprio i pull-down per capire se una porta NES/SNES è vuota,
quindi una porta vuota potrebbe sembrare un pad collegato. Soluzione: una
resistenza da **4,7 kΩ** tra ognuno dei 4 DATA NES/SNES (GP2–GP5) e GND.
Con il Pico classico (RP2040) non serve: per questo è quello consigliato.

---

## 3. Come fa a sapere che pad è collegato

Ogni pad viene "interrogato" e si capisce dalla risposta se c'è:

| Porta | Pad presente | Porta vuota |
|---|---|---|
| NES / SNES | Croce normale | DATA ha il pull-down → leggo "tutte le direzioni premute insieme", impossibile su una croce vera |
| N64 / GC | Risponde al comando "chi sei" (`0x00`) | Nessuna risposta entro ~0,3 ms |
| PlayStation | Terzo byte `0x5A` | DATA resta alto → `0xFF` |

I pad in uso (quello attivo, o i 4 giocatori) vengono letti **a ogni giro
da 1 ms**. Le porte senza giocatore vengono controllate una alla volta, ogni
8 ms, subito dopo (nello stesso giro, così non ritardano i pad in uso): ogni
porta è ricontrollata ogni ~70 ms. Un inserimento è confermato dopo 3 letture
buone di fila, una rimozione dopo 5 fallite: inserimenti "storti" o contatti
sporchi non fanno saltare la selezione. Tempi tipici: un pad appena inserito
diventa attivo in **~0,1–0,2 s**.

In multiplayer le letture vanno una dopo l'altra. Una lettura dura ~0,2 ms
(i 4 NES/SNES insieme), ~0,2 ms (N64) o ~0,45 ms (GameCube, PlayStation):
anche con 4 giocatori "lenti" il giro dura ~2 ms, quindi ogni pad è letto
**~500–1000 volte al secondo**, molto più di quanto serve (un gioco gira a
60 fotogrammi al secondo).

---

## 4. Firmware

Scritto in C con il Pico SDK e TinyUSB.

| File | Cosa fa |
|---|---|
| [firmware/src/config.h](firmware/src/config.h) | Pin, colori e luminosità LED, tempi di rilevamento: se cabli diversamente, cambi solo qui |
| [firmware/src/pads.h](firmware/src/pads.h) | Stato pad "normalizzato" e API dei driver |
| [firmware/src/snes.c](firmware/src/snes.c) | NES ×2 e SNES ×2, letti tutti insieme |
| [firmware/src/joybus.pio](firmware/src/joybus.pio) | Protocollo N64/GameCube in PIO (timing al quarto di µs) |
| [firmware/src/joybus.c](firmware/src/joybus.c) | N64 ×2 e GameCube ×2, una macchina PIO per porta; calibrazione stick GC |
| [firmware/src/psx.c](firmware/src/psx.c) | PlayStation ×2, mette il DualShock in analogico |
| [firmware/src/ws2812.pio](firmware/src/ws2812.pio), [leds.c](firmware/src/leds.c) | Catena di LED WS2812 su pio1 |
| [firmware/src/main.c](firmware/src/main.c) | Hot-plug, storico inserimenti, posti giocatore, modalità, manopola, colori LED, report USB |
| [firmware/src/usb_descriptors.c](firmware/src/usb_descriptors.c) | 1 o 4 gamepad HID "Retro Pad Hub" (uno per interfaccia USB), polling 1 ms |

Le risorse PIO del Pico sono usate così: **pio0** ha 4 macchine a stati, una
per ciascuna porta N64/GameCube; **pio1** pilota i LED.

### 4.1 Compilare (Linux, Arch/CachyOS)

```bash
sudo pacman -S --needed arm-none-eabi-gcc arm-none-eabi-newlib cmake git python
```

```bash
git clone --recurse-submodules https://github.com/raspberrypi/pico-sdk.git ~/pico-sdk
```

```bash
export PICO_SDK_PATH=~/pico-sdk
```

```bash
cd firmware && cp $PICO_SDK_PATH/external/pico_sdk_import.cmake . && mkdir -p build && cd build && cmake .. && make -j
```

Il comando va lanciato dalla cartella principale del repository.
Per un **Pico 2** aggiungi `-DPICO_BOARD=pico2` al comando `cmake` (e leggi §2.5).

`build/` e `pico_sdk_import.cmake` sono esclusi da git tramite `.gitignore`.

### 4.2 Caricare

Tieni premuto BOOTSEL sul Pico, collegalo al PC, copia
`build/retro_pad_hub.uf2` sul disco `RPI-RP2` che compare.

### 4.3 Provare senza RetroArch

```bash
evtest
```

Scegli "DIY Retro Pad Hub" e premi i tasti: vedi eventi per ogni pressione.

---

## 5. RetroArch

Il firmware converte ogni pad in un **layout unico per posizione fisica**
(sud/est/ovest/nord, come il RetroPad di RetroArch). Così basta un solo
profilo per tutti i pad e i core ricevono già i tasti giusti:

| RetroPad | NES | SNES | N64 | GameCube | PlayStation |
|---|---|---|---|---|---|
| B (sud) | B | B | A | A | Croce |
| A (est) | A | A | — | X | Cerchio |
| Y (ovest) | — | Y | B | B | Quadrato |
| X (nord) | — | X | — | Y | Triangolo |
| L / R | — | L / R | L / R | — / Z | L1 / R1 |
| L2 / R2 | — | — | Z / — | L / R (click) | L2 / R2 |
| Stick sx | — | — | stick | stick | stick sx |
| Stick dx | — | — | tasti C | C-stick | stick dx |
| Grilletti analogici | — | — | — | L / R | (digitali) |

Copia [retroarch/Retro Pad Hub.cfg](retroarch/Retro%20Pad%20Hub.cfg) in
`~/.config/retroarch/autoconfig/udev/`. Se qualche asse non torna, rifai il
binding da *Impostazioni → Input → Porta 1* e salva l'autoconfig: RetroArch
la riconoscerà ogni volta dal nome del dispositivo.

In **modalità singola**, per il PC il dispositivo è **sempre lo stesso
gamepad**: quando cambi pad RetroArch non si accorge di niente, nessuna
riassegnazione delle porte, nessun messaggio "controller disconnesso".

In **modalità multiplayer** il PC vede 4 gamepad con lo stesso nome, quindi lo
stesso profilo vale per tutti. RetroArch li assegna alle porte 1–4 in ordine
di interfaccia USB, che coincide con G1–G4. Se in un'installazione l'ordine
risultasse diverso, imposta una volta *Impostazioni → Input → Porta N →
Indice dispositivo*. Anche qui collegare o staccare pad non fa
sparire/apparire gamepad per RetroArch: il posto giocatore resta, solo senza
input.

---

## 6. Valutazioni

### 6.1 Pro
- **I pad restano tutti collegati**: si cambia pad inserendolo o con la
  manopola, senza staccare niente.
- **Singolo o multiplayer con un interruttore**, senza toccare il PC.
- **Un solo cavo** e posti giocatore stabili per RetroArch.
- **Latenza bassissima**: lettura a 1 kHz, report USB a 1 ms, invio solo
  quando cambia qualcosa. Meglio di quasi tutti gli adattatori commerciali
  (che spesso leggono a 60–125 Hz).
- **Pad originali, nessuna modifica** ai controller.
- **Il Pico è perfetto per Joybus**: il PIO genera N64/GC con timing preciso
  senza occupare la CPU.
- **Due porte per console**: multiplayer "vero" con i pad giusti per ogni
  gioco (due SNES, due GameCube…).
- **LED colorati per giocatore**: si vede a colpo d'occhio chi è G1, G2…
- **Pochi pin**: bus condivisi e LED su un filo solo, ne restano 6 liberi.

### 6.2 Contro / limiti
- **Serve un encoder, non un commutatore rotativo.** Con la selezione
  automatica la manopola deve poter "saltare" le porte vuote e il pad attivo
  può cambiare da solo: un commutatore con posizioni fisse finirebbe in
  contraddizione con il LED acceso.
- **Massimo 4 giocatori** in multiplayer (le porte sono 10): i pad in più
  aspettano un posto libero. Bastano per tutte queste console (N64 e
  GameCube arrivano a 4).
- **Più cablaggio e un regolatore in più** rispetto alla versione a 6 porte:
  conviene seriamente pensare a un PCB (§6.4).
- **In multiplayer, se stacchi il G1 quel posto resta vuoto** finché non
  colleghi un altro pad o giri la manopola. È voluto: così gli altri
  giocatori non cambiano numero a metà partita.
- **Cambiare modalità stacca e riattacca il dispositivo** al PC: meglio farlo
  fuori dal gioco.
- **Niente vibrazione** nella versione attuale.
- **Niente accessori N64** (Controller Pak, Transfer Pak).
- **Cloni NES/SNES** alimentati a 3,3 V possono avere problemi (raro).
- **Un pad NES/SNES clone difettoso** che manda dati casuali a porta "vuota"
  potrebbe essere visto come inserito: in quel caso basta staccarlo.
- **Firmware non ancora provato su hardware.** La logica di selezione è stata
  simulata sul PC; i protocolli seguono le specifiche, ma i timing
  (soprattutto PS1/PS2 e pad di terze parti) vanno verificati al banco, un
  pad alla volta.

### 6.3 Suggerimenti per la robustezza
- Resistenze **100 Ω in serie** su ogni linea verso i connettori: protezione
  economica da scariche e inserimenti a caldo, che qui sono la norma.
- Se un pad NES/SNES clone non va a 3,3 V: alimentalo a 5 V e metti un
  **traslatore di livello** (74LVC1T45, o un partitore 1k/2k) sul suo DATA.
- Un **array ESD** (es. USBLC6) sui connettori, se vuoi fare le cose per bene.

### 6.4 Possibili evoluzioni
1. **Vibrazione**: report HID di output → comando rumble GC
   (`0x40 0x03 0x01`), Rumble Pak N64, motori DualShock (servono 5–7 V sul
   pin 3, con un MOSFET).
2. **Ricordare il pad attivo** in flash tra un'accensione e l'altra.
3. **Altre console** sui pin liberi: Mega Drive/Master System (DB9), Atari,
   Saturn, Virtual Boy.
4. **PCB** su JLCPCB/PCBWay al posto della millefori: con 10 connettori è
   quasi d'obbligo, e i connettori si possono montare direttamente sul
   pannello.

### 6.5 Perché singolo E multiplayer, invece di solo multiplayer?
In multiplayer il Giocatore 1 è "il primo pad collegato": se giochi da solo e
passi dal NES alla PlayStation, devi ricordarti di girare la manopola per far
diventare G1 la PlayStation. In modalità singola invece il pad che usi è sempre il
Giocatore 1, automaticamente. L'interruttore ti dà il comportamento più
comodo per ogni situazione.

---

## 7. Ordine di montaggio consigliato

1. Pico su breadboard + regolatore esterno + catena di LED + encoder +
   interruttore: carica il firmware (tutti i LED spenti, nessun pad).
   Misura i 3,3 V del regolatore prima di collegare qualsiasi pad.
2. Aggiungi **una porta SNES** (la più semplice): il suo LED diventa bianco,
   i tasti si vedono in `evtest`.
3. Le altre 3 porte NES/SNES (stesso bus): ogni pad collegato diventa attivo
   e quello di prima diventa bianco tenue; prova la manopola e la rimozione.
   Poi metti l'interruttore su MULTI: in `evtest` compaiono 4 dispositivi e
   i LED diventano rosso, blu, …
4. **N64 e GameCube**, una porta alla volta (con il suo pull-up da 1k!).
5. PlayStation: prova prima un pad digitale, poi un DualShock, poi due
   insieme.
6. Trasferisci tutto su millefori/PCB e nella scatola.

Se un pad non risponde, il primo sospetto è la **piedinatura del
connettore**, il secondo i **pull-up**. Se i LED fanno colori strani o
sfarfallano, il sospetto è il **segnale a 3,3 V** (§2.4).
