#pragma once
#include <stdint.h>

// Quanti gamepad espone il dispositivo USB (1 = singolo, MAX_PLAYERS = multi).
// Si cambia solo con il dispositivo staccato dal bus (tud_disconnect).
extern uint8_t usb_gamepad_count;
