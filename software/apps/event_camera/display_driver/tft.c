#include "tft.h"

#include <stdbool.h>
#include <stddef.h>

#include "nrf_delay.h"
#include "nrf_gpio.h"

#include "pins.h"
#include "spi_bus.h"

// The ILI9341 accepts writes up to about 10 MHz; 8 MHz is SPIM2's maximum.
#define TFT_SPI_FREQ NRF_SPIM_FREQ_8M

// ILI9341 commands
#define CMD_SWRESET   0x01
#define CMD_SLPOUT    0x11
#define CMD_GAMMASET  0x26
#define CMD_DISPON    0x29
#define CMD_CASET     0x2A
#define CMD_PASET     0x2B
#define CMD_RAMWR     0x2C
#define CMD_MADCTL    0x36
#define CMD_VSCRSADD  0x37
#define CMD_PIXFMT    0x3A
#define CMD_FRMCTR1   0xB1
#define CMD_DFUNCTR   0xB6
#define CMD_PWCTR1    0xC0
#define CMD_PWCTR2    0xC1
#define CMD_VMCTR1    0xC5
#define CMD_VMCTR2    0xC7
#define CMD_GMCTRP1   0xE0
#define CMD_GMCTRN1   0xE1

// Memory access control: landscape (row/column exchange), BGR color order.
// If the picture is upside down, use 0xE8 instead (rotates by 180 degrees).
// If red and blue are swapped, remove the 0x08 (BGR) bit.
#define MADCTL_LANDSCAPE 0x28

// Pixels converted and sent per SPI transfer.
#define PIXEL_CHUNK 128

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
    uint16_t x_end = x + width - 1;
    uint16_t y_end = y + height - 1;
    uint8_t columns[4] = {(uint8_t)(x >> 8), (uint8_t)x,
                          (uint8_t)(x_end >> 8), (uint8_t)x_end};
    uint8_t rows[4] = {(uint8_t)(y >> 8), (uint8_t)y,
                       (uint8_t)(y_end >> 8), (uint8_t)y_end};
    tft_command(CMD_CASET, columns, sizeof(columns));
    tft_command(CMD_PASET, rows, sizeof(rows));

    tft_select();
    nrf_gpio_pin_clear(PIN_TFT_DC);
    spi_bus_transfer(CMD_RAMWR);
    nrf_gpio_pin_set(PIN_TFT_DC);
}

void tft_init(void) {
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
    nrf_delay_ms(150);

    tft_command(CMD_SWRESET, NULL, 0);
    nrf_delay_ms(150);

    // Startup sequence for the ILI9341, following Adafruit's driver.
    // The first six are undocumented vendor settings Adafruit sends as-is.
    static const uint8_t vendor_ef[] = {0x03, 0x80, 0x02};
    static const uint8_t power_b[] = {0x00, 0xC1, 0x30};
    static const uint8_t power_seq[] = {0x64, 0x03, 0x12, 0x81};
    static const uint8_t timing_a[] = {0x85, 0x00, 0x78};
    static const uint8_t power_a[] = {0x39, 0x2C, 0x00, 0x34, 0x02};
    static const uint8_t pump_ratio[] = {0x20};
    static const uint8_t timing_b[] = {0x00, 0x00};
    static const uint8_t pwctr1[] = {0x23};
    static const uint8_t pwctr2[] = {0x10};
    static const uint8_t vmctr1[] = {0x3E, 0x28};
    static const uint8_t vmctr2[] = {0x86};
    static const uint8_t madctl[] = {MADCTL_LANDSCAPE};
    static const uint8_t vscrsadd[] = {0x00, 0x00}; // 16-bit scroll start address
    static const uint8_t pixfmt[] = {0x55};  // 16 bits per pixel (RGB565)
    static const uint8_t frmctr1[] = {0x00, 0x18};
    static const uint8_t dfunctr[] = {0x08, 0x82, 0x27};
    static const uint8_t gamma_3g_off[] = {0x00};
    static const uint8_t gammaset[] = {0x01};
    static const uint8_t gamma_pos[] = {0x0F, 0x31, 0x2B, 0x0C, 0x0E, 0x08,
                                        0x4E, 0xF1, 0x37, 0x07, 0x10, 0x03,
                                        0x0E, 0x09, 0x00};
    static const uint8_t gamma_neg[] = {0x00, 0x0E, 0x14, 0x03, 0x11, 0x07,
                                        0x31, 0xC1, 0x48, 0x08, 0x0F, 0x0C,
                                        0x31, 0x36, 0x0F};

    tft_command(0xEF, vendor_ef, sizeof(vendor_ef));
    tft_command(0xCF, power_b, sizeof(power_b));
    tft_command(0xED, power_seq, sizeof(power_seq));
    tft_command(0xE8, timing_a, sizeof(timing_a));
    tft_command(0xCB, power_a, sizeof(power_a));
    tft_command(0xF7, pump_ratio, sizeof(pump_ratio));
    tft_command(0xEA, timing_b, sizeof(timing_b));
    tft_command(CMD_PWCTR1, pwctr1, sizeof(pwctr1));
    tft_command(CMD_PWCTR2, pwctr2, sizeof(pwctr2));
    tft_command(CMD_VMCTR1, vmctr1, sizeof(vmctr1));
    tft_command(CMD_VMCTR2, vmctr2, sizeof(vmctr2));
    tft_command(CMD_MADCTL, madctl, sizeof(madctl));
    tft_command(CMD_VSCRSADD, vscrsadd, sizeof(vscrsadd));
    tft_command(CMD_PIXFMT, pixfmt, sizeof(pixfmt));
    tft_command(CMD_FRMCTR1, frmctr1, sizeof(frmctr1));
    tft_command(CMD_DFUNCTR, dfunctr, sizeof(dfunctr));
    tft_command(0xF2, gamma_3g_off, sizeof(gamma_3g_off));
    tft_command(CMD_GAMMASET, gammaset, sizeof(gammaset));
    tft_command(CMD_GMCTRP1, gamma_pos, sizeof(gamma_pos));
    tft_command(CMD_GMCTRN1, gamma_neg, sizeof(gamma_neg));

    tft_command(CMD_SLPOUT, NULL, 0);
    nrf_delay_ms(150);

    // Clear the screen memory before turning the screen on.
    tft_fill_screen(TFT_BLACK);
    tft_command(CMD_DISPON, NULL, 0);
    nrf_delay_ms(150);
}

void tft_fill_rect(int16_t x, int16_t y, int16_t width, int16_t height,
                   uint16_t color) {
    // Clip to the screen.
    if (x < 0) { width += x; x = 0; }
    if (y < 0) { height += y; y = 0; }
    if (x + width > TFT_WIDTH) { width = TFT_WIDTH - x; }
    if (y + height > TFT_HEIGHT) { height = TFT_HEIGHT - y; }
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

void tft_fill_screen(uint16_t color) {
    tft_fill_rect(0, 0, TFT_WIDTH, TFT_HEIGHT, color);
}

void tft_draw_pixels(int16_t x, int16_t y, int16_t width, int16_t height,
                     const uint16_t *pixels) {
    if (pixels == NULL || width <= 0 || height <= 0) {
        return;
    }

    // Work out the visible part of the block.
    int16_t first_col = x < 0 ? -x : 0;
    int16_t first_row = y < 0 ? -y : 0;
    int16_t last_col = (x + width > TFT_WIDTH) ? TFT_WIDTH - x : width;
    int16_t last_row = (y + height > TFT_HEIGHT) ? TFT_HEIGHT - y : height;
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
