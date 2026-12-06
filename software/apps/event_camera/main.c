#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "nrf_delay.h"
#include "nrf_gpio.h"

#include "camera.h"
#include "uart.h"
#include "pins.h"
#include "spi_bus.h"
#include "picture_view.h"
#include "storage.h"
#include "tft.h"

// Ignore new triggers for this long after a capture, so one movement doesn't
// produce a burst of pictures.
#define TRIGGER_HOLDOFF_MS 2000

// Show progress until a saved picture is ready to display.
#define COLOR_WAITING   TFT_BLUE
#define COLOR_CAPTURING TFT_YELLOW
#define COLOR_ERROR     TFT_RED

// Send the captured JPEG with the length-prefixed binary format used by receiver.cpp.
// Only raw image bytes may follow the header; diagnostic text stays outside it.
static void send_picture_over_serial(void) {
    uint8_t chunk[64];
    uint32_t count;
    uint32_t total = 0;
    const uint32_t image_size = camLength();
    uint8_t header[8] = {
        'I', 'M', 'G', '0',
        (uint8_t)(image_size),
        (uint8_t)(image_size >> 8),
        (uint8_t)(image_size >> 16),
        (uint8_t)(image_size >> 24)
    };

    if (!uart_send(header, sizeof(header))) {
        printf("ARDUCAM_ERROR serial header write failed\n");
        return;
    }
    while ((count = camReadPicture(chunk, sizeof(chunk))) > 0) {
        if (!uart_send(chunk, count)) {
            printf("ARDUCAM_ERROR serial write failed\n");
            return;
        }
        total += count;
    }
    printf("ARDUCAM_END %lu\n", (unsigned long)total);
}

// Capture a JPEG, save it to the SD card, and reopen that file for the screen.
// Startup requires the SD card; later triggers can fall back to the computer.
static void capture_picture(bool require_sd) {
    tft_fill_screen(COLOR_CAPTURING);
    if (require_sd && !storageIsReady()) {
        printf("Startup capture needs an SD card to save and display the picture\n");
        tft_fill_screen(COLOR_ERROR);
        return;
    }

    if (!camTakePicture()) {
        printf("ARDUCAM_ERROR capture failed\n");
        tft_fill_screen(COLOR_ERROR);
        return;
    }

    if (!storageIsReady()) {
        send_picture_over_serial();
        tft_fill_screen(COLOR_WAITING);
        return;
    }

    char name[STORAGE_NAME_LENGTH];
    uint32_t size = 0;
    if (!storageSavePicture(name, &size)) {
        tft_fill_screen(COLOR_ERROR);
        return;
    }
    printf("Saved %s (%lu bytes)\n", name, (unsigned long)size);

    // Display the exact file just saved, using the SD card as the JPEG source.
    if (!pictureShow(name)) {
        tft_fill_screen(COLOR_ERROR);
        return;
    }
    printf("Displayed %s from SD card\n", name);
}

int main(void)
{
    // Keep each serial write below the UART retarget's 255-byte limit.
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("Event camera started!\n");

    // Wait one second after reset before initializing the camera and taking a picture.
    nrf_delay_ms(1000);

    // Deselect every device on the shared SPI bus before talking to any of them.
    if (!spi_bus_init()) {
        printf("Startup stopped: SPI bus initialization failed\n");
        while (1) {
            nrf_delay_ms(1000);
        }
    }

    nrf_gpio_cfg_input(PIN_PIR, NRF_GPIO_PIN_PULLDOWN);
    nrf_gpio_cfg_input(PIN_BUTTON, NRF_GPIO_PIN_PULLUP);

    tft_init();
    tft_fill_screen(COLOR_WAITING);

    // Initialize the camera before using the SD card on the shared SPI bus.
    if (!camInit()) {
        printf("ARDUCAM_ERROR camera initialization failed\n");
        tft_fill_screen(COLOR_ERROR);
        while (1) {
        }
    }

    if (!storageInit()) {
        printf("SD card unavailable; button and motion captures will use serial\n");
    }

    // Every reset captures, saves, and displays one photo without a computer.
    capture_picture(true);

    bool pir_was_high = nrf_gpio_pin_read(PIN_PIR);
    bool button_was_down = !nrf_gpio_pin_read(PIN_BUTTON);

    while (1) {
        bool pir_high = nrf_gpio_pin_read(PIN_PIR);
        bool button_down = !nrf_gpio_pin_read(PIN_BUTTON);

        // Trigger when motion starts or when button A is pressed.
        bool motion_started = pir_high && !pir_was_high;
        bool button_pressed = button_down && !button_was_down;
        pir_was_high = pir_high;
        button_was_down = button_down;

        if (motion_started || button_pressed) {
            printf("Trigger: %s\n", motion_started ? "motion" : "button");
            capture_picture(false);
            nrf_delay_ms(TRIGGER_HOLDOFF_MS);

            // Don't treat motion that continued through the holdoff as new.
            pir_was_high = nrf_gpio_pin_read(PIN_PIR);
            button_was_down = !nrf_gpio_pin_read(PIN_BUTTON);
        }

        nrf_delay_ms(10);
    }

    return 0;
}
