// Catena di LED WS2812 su un solo pin, pilotata da pio1 (pio0 è tutto per Joybus)
#include "pico/stdlib.h"
#include "hardware/pio.h"
#include "config.h"
#include "pads.h"
#include "ws2812.pio.h"

#define led_pio pio1
static uint led_sm;

void leds_init(void) {
    uint offset = pio_add_program(led_pio, &ws2812_program);
    led_sm = (uint)pio_claim_unused_sm(led_pio, true);
    ws2812_program_init(led_pio, led_sm, offset, PIN_LED_DATA);
}

void leds_show(const uint8_t rgb[][3], int count) {
    for (int i = 0; i < count; i++) {
        // I WS2812 vogliono l'ordine G, R, B, allineato ai bit alti
        uint32_t grb = ((uint32_t)rgb[i][1] << 16) | ((uint32_t)rgb[i][0] << 8) | rgb[i][2];
        pio_sm_put_blocking(led_pio, led_sm, grb << 8);
    }
    // Il "reset" (linea bassa > 50 us) arriva da solo: aggiorniamo ogni 20 ms
}
