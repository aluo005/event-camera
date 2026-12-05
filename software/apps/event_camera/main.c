#include <stdio.h>
#include "camera.h"
#include "uart.h"
#include "nrf_delay.h"

int main(void)
{
    // Keep each serial write below the UART retarget's 255-byte limit.
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("Event camera started!\n");

    // Wait one second after reset before initializing the camera and taking a picture.
    nrf_delay_ms(1000);

    if (camInit() && camTakePicture()) {
        uint8_t chunk[64];
        uint32_t count;
        uint32_t total = 0;

        uint32_t image_size = camLength();
        uint8_t header[8] = {
            'I', 'M', 'G', '0',
            (uint8_t)(image_size),
            (uint8_t)(image_size >> 8),
            (uint8_t)(image_size >> 16),
            (uint8_t)(image_size >> 24)
        };
        uart_send(header, sizeof(header));

        // Only raw JPEG bytes may follow the header; text would corrupt the payload.
        while ((count = camReadPicture(chunk, sizeof(chunk))) > 0) {
            if (!uart_send(chunk, count)) {
                printf("ARDUCAM_ERROR failed to send all bytes\n");
                break;
            }
            total += count;
        }

        if (count == 0) {
            printf("ARDUCAM_END %lu\n", (unsigned long)total);
        }
    } else {
        printf("ARDUCAM_ERROR camera initialization or capture failed\n");
    }

    while (1) {
        // Capture only once per reset.
    }

    return 0;
}
