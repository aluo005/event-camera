#pragma once

// Pin assignments for the event camera hardware.
//
// The Arducam, the microSD slot and the ILI9341 screen share one SPI bus.
// Each has its own chip select; only one may be low at a time.

#include "microbit_v2.h"

// Shared SPI bus
#define PIN_SPI_SCK   EDGE_P13
#define PIN_SPI_MOSI  EDGE_P15
#define PIN_SPI_MISO  EDGE_P14   // Arducam MISO only
// The SD slot on the screen board keeps driving MISO while deselected, which
// corrupts the camera's data, so the card gets its own MISO line. The SPI
// peripheral reads from whichever pin belongs to the selected device.
#define PIN_SD_MISO   EDGE_P9    // 3.2" TFT board "MISO" (NFC pin, used as GPIO)

// Chip selects (all active low)
#define PIN_CAM_CS    EDGE_P16
#define PIN_TFT_CS    EDGE_P0    // 3.2" TFT board "CS"
#define PIN_SD_CS     EDGE_P2    // 3.2" TFT board "Card CS"

// Screen control
#define PIN_TFT_DC    EDGE_P1    // 3.2" TFT board "D/C"
#define PIN_TFT_RST   EDGE_P8    // 3.2" TFT board "RST"

// Triggers
#define PIN_PIR       EDGE_P12   // PIR OUT, high while motion is detected
#define PIN_BUTTON    BTN_A      // manual trigger, low while pressed
