#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "ArducamCamera.h"

bool camInit(void);

// Capture a 320x240 JPEG into the camera's FIFO, replacing the previous image.
// Call camInit() first. Returns false if capture does not finish within 5 seconds.
bool camTakePicture(void);

// Read the captured JPEG in chunks. Returns bytes read, or 0 when exhausted
// or given an invalid buffer. Read the image before taking another picture.
uint32_t camReadPicture(uint8_t *buffer, uint32_t length);

uint32_t camLength(void);
