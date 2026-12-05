#pragma once

// Show a JPEG file from the microSD card on the screen.

#include <stdbool.h>

// Decode the named JPEG (for example "IMG00001.JPG") straight from the card
// to the screen. The picture is scaled down by 2, 4 or 8 if needed to fit and
// is centered, with black bars around it. Only baseline JPEGs are supported.
// Returns false if the file can't be opened or decoded.
bool pictureShow(const char *name);
