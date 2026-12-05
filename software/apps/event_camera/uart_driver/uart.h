#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "nrfx_uarte.h"
#include "ArducamCamera.h"

// this folder is simply a wrapper, since uart has already been intialized and used for printf/fwrite

bool uart_send(const uint8_t *data, size_t length);


