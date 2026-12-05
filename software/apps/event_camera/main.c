#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "nrf_delay.h"
#include "nrf_gpio.h"

#include "camera.h"
#include "uart.h"
#include "picture_view.h"
#include "pins.h"
#include "spi_bus.h"
#include "st7735.h"
#include "storage.h"

// Ignore new triggers for this long after a capture, so one movement doesn't
// produce a burst of pictures.
#define TRIGGER_HOLDOFF_MS 2000

// Screen colors used as status when no picture is shown.
#define COLOR_WAITING   ST7735_BLUE
#define COLOR_CAPTURING ST7735_YELLOW
#define COLOR_ERROR     ST7735_RED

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

// Take one picture, then save it to the SD card, or send it over serial if
// there is no card.
static void capture_picture(void) {
    st7735_fill_screen(COLOR_CAPTURING);

    if (!camTakePicture()) {
        printf("ARDUCAM_ERROR capture failed\n");
        st7735_fill_screen(COLOR_ERROR);
        return;
    }

    if (!storageIsReady()) {
        send_picture_over_serial();
        st7735_fill_screen(COLOR_WAITING);
        return;
    }

    char name[STORAGE_NAME_LENGTH];
    uint32_t size = 0;
    if (!storageSavePicture(name, &size)) {
        st7735_fill_screen(COLOR_ERROR);
        return;
    }

    printf("Saved %s (%lu bytes)\n", name, (unsigned long)size);

    // Show the saved file, read back from the card.
    if (!pictureShow(name)) {
        st7735_fill_screen(COLOR_ERROR);
    }
}

int main(void)
{
    // Keep each serial write below the UART retarget's 255-byte limit.
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("Event camera started!\n");

    // Wait one second after reset before initializing the camera and taking a picture.
    nrf_delay_ms(1000);

    // Deselect every device on the shared SPI bus before talking to any of them.
    spi_bus_init();

    nrf_gpio_cfg_input(PIN_PIR, NRF_GPIO_PIN_PULLDOWN);
    nrf_gpio_cfg_input(PIN_BUTTON, NRF_GPIO_PIN_PULLUP);

    st7735_init();
    st7735_fill_screen(COLOR_WAITING);

    // The camera must finish starting up before the SD card is used: the
    // Arducam library holds the camera's chip select low until then.
    if (!camInit()) {
        printf("ARDUCAM_ERROR camera initialization failed\n");
        st7735_fill_screen(COLOR_ERROR);
        while (1) {
        }
    }

    if (!storageInit()) {
        printf("No SD card, pictures will be sent over serial\n");
    }

    // Take one picture at startup as a self-test.
    capture_picture();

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
            capture_picture();
            nrf_delay_ms(TRIGGER_HOLDOFF_MS);

            // Don't treat motion that continued through the holdoff as new.
            pir_was_high = nrf_gpio_pin_read(PIN_PIR);
            button_was_down = !nrf_gpio_pin_read(PIN_BUTTON);
        }

        nrf_delay_ms(10);
    }

    return 0;
}
