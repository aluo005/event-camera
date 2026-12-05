#pragma once

// Driver for the ILI9341 screen on Adafruit's 3.2" TFT breakout, in SPI mode
// (IM1, IM2 and IM3 jumpers closed on the back). Used in landscape: 320 pixels
// wide, 240 tall. Write-only.
//
// Named tft.c rather than ili9341.c because the nRF5 SDK has its own
// ili9341.c on the build's source search path.

#include <stdint.h>

#define TFT_WIDTH  320
#define TFT_HEIGHT 240

// RGB565 colors
#define TFT_BLACK  0x0000
#define TFT_WHITE  0xFFFF
#define TFT_RED    0xF800
#define TFT_GREEN  0x07E0
#define TFT_BLUE   0x001F
#define TFT_YELLOW 0xFFE0

// Reset the screen and run its startup sequence. Leaves the screen black.
void tft_init(void);

void tft_fill_screen(uint16_t color);
void tft_fill_rect(int16_t x, int16_t y, int16_t width, int16_t height,
                   uint16_t color);

// Draw a block of RGB565 pixels, row by row, with its top-left corner at
// (x, y). Parts that fall outside the screen are clipped.
void tft_draw_pixels(int16_t x, int16_t y, int16_t width, int16_t height,
                     const uint16_t *pixels);
