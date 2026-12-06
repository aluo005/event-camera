#pragma once

// Picture storage on the microSD card (FAT32, through FatFs).
// Pictures are saved in the card's top folder as PIC00001.JPG, PIC00002.JPG...

#include <stdbool.h>
#include <stdint.h>

// Length of a picture file name including the terminator ("PIC00001.JPG").
#define STORAGE_NAME_LENGTH 13

// Mount the card and find the next free picture number.
// Returns false if there is no usable card.
bool storageInit(void);

bool storageIsReady(void);

// Save the picture waiting in the camera to a new file. Call camTakePicture()
// first. On success, copies the file name into name (STORAGE_NAME_LENGTH
// bytes) and the size in bytes into size; either may be NULL.
bool storageSavePicture(char *name, uint32_t *size);
