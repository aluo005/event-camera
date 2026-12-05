#include "st7735.h"

#include <stdbool.h>
#include <stddef.h>

#include "nrf_delay.h"
#include "nrf_gpio.h"

#include "pins.h"
#include "spi_bus.h"

#define TFT_SPI_FREQ NRF_SPIM_FREQ_8M

// ST7735 commands
#define CMD_SWRESET 0x01
#define CMD_SLPOUT  0x11
#define CMD_NORON   0x13
#define CMD_INVOFF  0x20
#define CMD_DISPON  0x29
#define CMD_CASET   0x2A
#define CMD_RASET   0x2B
#define CMD_RAMWR   0x2C
#define CMD_MADCTL  0x36
#define CMD_COLMOD  0x3A
#define CMD_FRMCTR1 0xB1
#define CMD_FRMCTR2 0xB2
#define CMD_FRMCTR3 0xB3
#define CMD_INVCTR  0xB4
#define CMD_PWCTR1  0xC0
#define CMD_PWCTR2  0xC1
#define CMD_PWCTR3  0xC2
#define CMD_PWCTR4  0xC3
#define CMD_PWCTR5  0xC4
#define CMD_VMCTR1  0xC5
#define CMD_GMCTRP1 0xE0
#define CMD_GMCTRN1 0xE1

// Memory access control: landscape, RGB color order.
// If the picture is upside down, use 0x60 instead (rotates by 180 degrees).
// If red and blue are swapped, add 0x08 (BGR color order).
#define MADCTL_LANDSCAPE 0xA0

// Pixels converted and sent per SPI transfer.
#define PIXEL_CHUNK 64

static void tft_select(void) {
    spi_bus_set_freq(TFT_SPI_FREQ);
    nrf_gpio_pin_clear(PIN_TFT_CS);
}

static void tft_deselect(void) {
    nrf_gpio_pin_set(PIN_TFT_CS);
}

// Send a command byte followed by its parameter bytes (D/C low, then high).
static void tft_command(uint8_t command, const uint8_t *params, size_t count) {
    tft_select();
    nrf_gpio_pin_clear(PIN_TFT_DC);
    spi_bus_transfer(command);
    nrf_gpio_pin_set(PIN_TFT_DC);
    if (count > 0) {
        spi_bus_write(params, count);
    }
    tft_deselect();
}

// Set the drawing rectangle and leave the screen selected, ready for pixels.
static void tft_begin_pixels(uint16_t x, uint16_t y, uint16_t width,
                             uint16_t height) {
    uint8_t columns[4] = {0, (uint8_t)x, 0, (uint8_t)(x + width - 1)};
    uint8_t rows[4] = {0, (uint8_t)y, 0, (uint8_t)(y + height - 1)};
    tft_command(CMD_CASET, columns, sizeof(columns));
    tft_command(CMD_RASET, rows, sizeof(rows));

    tft_select();
    nrf_gpio_pin_clear(PIN_TFT_DC);
    spi_bus_transfer(CMD_RAMWR);
    nrf_gpio_pin_set(PIN_TFT_DC);
}

void st7735_init(void) {
    spi_bus_init();

    nrf_gpio_pin_set(PIN_TFT_DC);
    nrf_gpio_cfg_output(PIN_TFT_DC);
    nrf_gpio_pin_set(PIN_TFT_RST);
    nrf_gpio_cfg_output(PIN_TFT_RST);

    // Hardware reset
    nrf_delay_ms(10);
    nrf_gpio_pin_clear(PIN_TFT_RST);
    nrf_delay_ms(10);
    nrf_gpio_pin_set(PIN_TFT_RST);
    nrf_delay_ms(120);

    // Startup sequence for the ST7735R, following Adafruit's driver.
    tft_command(CMD_SWRESET, NULL, 0);
    nrf_delay_ms(150);
    tft_command(CMD_SLPOUT, NULL, 0);
    nrf_delay_ms(500);

    static const uint8_t frmctr1[] = {0x01, 0x2C, 0x2D};
    static const uint8_t frmctr3[] = {0x01, 0x2C, 0x2D, 0x01, 0x2C, 0x2D};
    static const uint8_t invctr[] = {0x07};
    static const uint8_t pwctr1[] = {0xA2, 0x02, 0x84};
    static const uint8_t pwctr2[] = {0xC5};
    static const uint8_t pwctr3[] = {0x0A, 0x00};
    static const uint8_t pwctr4[] = {0x8A, 0x2A};
    static const uint8_t pwctr5[] = {0x8A, 0xEE};
    static const uint8_t vmctr1[] = {0x0E};
    static const uint8_t madctl[] = {MADCTL_LANDSCAPE};
    static const uint8_t colmod[] = {0x05};  // 16 bits per pixel (RGB565)
    static const uint8_t gamma_pos[] = {0x02, 0x1C, 0x07, 0x12, 0x37, 0x32,
                                        0x29, 0x2D, 0x29, 0x25, 0x2B, 0x39,
                                        0x00, 0x01, 0x03, 0x10};
    static const uint8_t gamma_neg[] = {0x03, 0x1D, 0x07, 0x06, 0x2E, 0x2C,
                                        0x29, 0x2D, 0x2E, 0x2E, 0x37, 0x3F,
                                        0x00, 0x00, 0x02, 0x10};

    tft_command(CMD_FRMCTR1, frmctr1, sizeof(frmctr1));
    tft_command(CMD_FRMCTR2, frmctr1, sizeof(frmctr1));
    tft_command(CMD_FRMCTR3, frmctr3, sizeof(frmctr3));
    tft_command(CMD_INVCTR, invctr, sizeof(invctr));
    tft_command(CMD_PWCTR1, pwctr1, sizeof(pwctr1));
    tft_command(CMD_PWCTR2, pwctr2, sizeof(pwctr2));
    tft_command(CMD_PWCTR3, pwctr3, sizeof(pwctr3));
    tft_command(CMD_PWCTR4, pwctr4, sizeof(pwctr4));
    tft_command(CMD_PWCTR5, pwctr5, sizeof(pwctr5));
    tft_command(CMD_VMCTR1, vmctr1, sizeof(vmctr1));
    tft_command(CMD_INVOFF, NULL, 0);
    tft_command(CMD_MADCTL, madctl, sizeof(madctl));
    tft_command(CMD_COLMOD, colmod, sizeof(colmod));
    tft_command(CMD_GMCTRP1, gamma_pos, sizeof(gamma_pos));
    tft_command(CMD_GMCTRN1, gamma_neg, sizeof(gamma_neg));
    tft_command(CMD_NORON, NULL, 0);
    nrf_delay_ms(10);

    // Clear the screen memory before turning the screen on.
    st7735_fill_screen(ST7735_BLACK);
    tft_command(CMD_DISPON, NULL, 0);
    nrf_delay_ms(100);
}

void st7735_fill_rect(int16_t x, int16_t y, int16_t width, int16_t height,
                      uint16_t color) {
    // Clip to the screen.
    if (x < 0) { width += x; x = 0; }
    if (y < 0) { height += y; y = 0; }
    if (x + width > ST7735_WIDTH) { width = ST7735_WIDTH - x; }
    if (y + height > ST7735_HEIGHT) { height = ST7735_HEIGHT - y; }
    if (width <= 0 || height <= 0) {
        return;
    }

    // The screen takes the high byte of each pixel first.
    uint8_t chunk[PIXEL_CHUNK * 2];
    for (size_t i = 0; i < PIXEL_CHUNK; i++) {
        chunk[2 * i] = (uint8_t)(color >> 8);
        chunk[2 * i + 1] = (uint8_t)color;
    }

    tft_begin_pixels(x, y, width, height);
    uint32_t remaining = (uint32_t)width * (uint32_t)height;
    while (remaining > 0) {
        uint32_t count = remaining > PIXEL_CHUNK ? PIXEL_CHUNK : remaining;
        spi_bus_write(chunk, count * 2);
        remaining -= count;
    }
    tft_deselect();
}

void st7735_fill_screen(uint16_t color) {
    st7735_fill_rect(0, 0, ST7735_WIDTH, ST7735_HEIGHT, color);
}

void st7735_draw_pixels(int16_t x, int16_t y, int16_t width, int16_t height,
                        const uint16_t *pixels) {
    if (pixels == NULL || width <= 0 || height <= 0) {
        return;
    }

    // Work out the visible part of the block.
    int16_t first_col = x < 0 ? -x : 0;
    int16_t first_row = y < 0 ? -y : 0;
    int16_t last_col = (x + width > ST7735_WIDTH) ? ST7735_WIDTH - x : width;
    int16_t last_row = (y + height > ST7735_HEIGHT) ? ST7735_HEIGHT - y : height;
    if (first_col >= last_col || first_row >= last_row) {
        return;
    }

    tft_begin_pixels(x + first_col, y + first_row, last_col - first_col,
                     last_row - first_row);

    uint8_t chunk[PIXEL_CHUNK * 2];
    size_t used = 0;
    for (int16_t row = first_row; row < last_row; row++) {
        const uint16_t *source = pixels + (size_t)row * width;
        for (int16_t col = first_col; col < last_col; col++) {
            uint16_t pixel = source[col];
            chunk[used++] = (uint8_t)(pixel >> 8);
            chunk[used++] = (uint8_t)pixel;
            if (used == sizeof(chunk)) {
                spi_bus_write(chunk, used);
                used = 0;
            }
        }
    }
    if (used > 0) {
        spi_bus_write(chunk, used);
    }
    tft_deselect();
}
