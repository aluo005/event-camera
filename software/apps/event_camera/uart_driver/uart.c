#include "uart.h"

bool uart_send(const uint8_t *data, size_t length) {
    while (length > 0) {
        size_t chunk_size = length > 255 ? 255 : length;

        if (fwrite(data, 1, chunk_size, stdout) != chunk_size) {
            return false;
        }

        length -= chunk_size;
        data += chunk_size;
    }

    return fflush(stdout) == 0;
}

