#pragma once

// Pin assignments for the event camera hardware.
//
// The Arducam, the microSD slot and the ST7735R screen share one SPI bus.
// Each has its own chip select; only one may be low at a time.

#include "microbit_v2.h"

// Shared SPI bus
#define PIN_SPI_SCK   EDGE_P13
#define PIN_SPI_MOSI  EDGE_P15
#define PIN_SPI_MISO  EDGE_P14

// Chip selects (all active low)
#define PIN_CAM_CS    EDGE_P16
#define PIN_SD_CS     EDGE_P12   // Adafruit #358 CARD_CS
#define PIN_TFT_CS    EDGE_P8    // Adafruit #358 TFT_CS

// Screen control
#define PIN_TFT_DC    EDGE_P9    // Adafruit #358 D/C
#define PIN_TFT_RST   EDGE_P2    // Adafruit #358 RESET

// Triggers
#define PIN_PIR       EDGE_P1    // PIR output, high while motion is detected
#define PIN_BUTTON    BTN_A      // manual trigger, low while pressed
