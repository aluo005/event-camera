#pragma once

// Driver for the ST7735R screen on the Adafruit 1.8" TFT breakout (#358),
// used in landscape: 160 pixels wide, 128 pixels tall. Write-only.

#include <stdint.h>

#define ST7735_WIDTH  160
#define ST7735_HEIGHT 128

// RGB565 colors
#define ST7735_BLACK  0x0000
#define ST7735_WHITE  0xFFFF
#define ST7735_RED    0xF800
#define ST7735_GREEN  0x07E0
#define ST7735_BLUE   0x001F
#define ST7735_YELLOW 0xFFE0

// Reset the screen and run its startup sequence. Leaves the screen black.
void st7735_init(void);

void st7735_fill_screen(uint16_t color);
void st7735_fill_rect(int16_t x, int16_t y, int16_t width, int16_t height,
                      uint16_t color);

// Draw a block of RGB565 pixels, row by row, with its top-left corner at
// (x, y). Parts that fall outside the screen are clipped.
void st7735_draw_pixels(int16_t x, int16_t y, int16_t width, int16_t height,
                        const uint16_t *pixels);
