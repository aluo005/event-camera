#include <stdio.h>
#include "camera.h"

int main(void)
{
    // Keep each serial write below the UART retarget's 255-byte limit.
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("Event camera started!\n");

    if (camInit() && camTakePicture()) {
        uint8_t chunk[64];
        char line[sizeof(chunk) * 2 + 1];
        const char hex[] = "0123456789abcdef";
        uint32_t count;
        uint32_t total = 0;

        printf("ARDUCAM_BEGIN\n");
        while ((count = camReadPicture(chunk, sizeof(chunk))) > 0) {
            // Hex encoding keeps JPEG bytes separate from serial text output.
            for (uint32_t i = 0; i < count; i++) {
                line[2 * i] = hex[chunk[i] >> 4];
                line[2 * i + 1] = hex[chunk[i] & 0x0f];
            }
            line[2 * count] = '\n';
            if (fwrite(line, 1, 2 * count + 1, stdout) != 2 * count + 1) {
                printf("ARDUCAM_ERROR serial write failed\n");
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
