#include "storage.h"

#include <stdio.h>
#include <string.h>

#include "camera.h"
#include "ff.h"

// Matches the card's sector size, so each write goes straight to the card.
#define SAVE_CHUNK 512

#define MAX_PICTURE_NUMBER 99999UL

static FATFS filesystem;
static bool mounted = false;
static uint32_t next_number = 1;

// Return the number in a name like "IMG00042.JPG", or 0 if it doesn't match.
static uint32_t picture_number(const char *name) {
    if (strlen(name) != 12 || strncmp(name, "IMG", 3) != 0 ||
        strcmp(name + 8, ".JPG") != 0) {
        return 0;
    }

    uint32_t number = 0;
    for (int i = 3; i < 8; i++) {
        if (name[i] < '0' || name[i] > '9') {
            return 0;
        }
        number = number * 10 + (uint32_t)(name[i] - '0');
    }
    return number;
}

bool storageInit(void) {
    mounted = false;

    FRESULT result = f_mount(&filesystem, "", 1);
    if (result != FR_OK) {
        printf("SD card mount failed: FatFs error %d\n", (int)result);
        return false;
    }

    // Continue numbering after the highest picture already on the card.
    DIR dir;
    FILINFO info;
    uint32_t highest = 0;
    result = f_opendir(&dir, "/");
    if (result != FR_OK) {
        printf("SD card folder read failed: FatFs error %d\n", (int)result);
        return false;
    }
    while (f_readdir(&dir, &info) == FR_OK && info.fname[0] != '\0') {
        uint32_t number = picture_number(info.fname);
        if (number > highest) {
            highest = number;
        }
    }
    f_closedir(&dir);

    next_number = highest + 1;
    mounted = true;
    printf("SD card mounted, next picture is IMG%05lu.JPG\n",
           (unsigned long)next_number);
    return true;
}

bool storageIsReady(void) {
    return mounted;
}

bool storageSavePicture(char *name, uint32_t *size) {
    static FIL file;
    static uint8_t chunk[SAVE_CHUNK];

    if (!mounted) {
        return false;
    }
    if (next_number > MAX_PICTURE_NUMBER) {
        printf("SD card has used every picture number\n");
        return false;
    }

    char file_name[STORAGE_NAME_LENGTH];
    snprintf(file_name, sizeof(file_name), "IMG%05lu.JPG",
             (unsigned long)next_number);

    FRESULT result = f_open(&file, file_name, FA_WRITE | FA_CREATE_NEW);
    if (result != FR_OK) {
        printf("Could not create %s: FatFs error %d\n", file_name, (int)result);
        return false;
    }

    // Stream the picture from the camera's memory to the card. The camera and
    // the card take turns on the SPI bus, one chunk at a time.
    uint32_t total = 0;
    uint32_t count;
    while ((count = camReadPicture(chunk, sizeof(chunk))) > 0) {
        UINT written = 0;
        result = f_write(&file, chunk, count, &written);
        if (result != FR_OK || written != count) {
            printf("Write to %s failed: FatFs error %d\n", file_name,
                   (int)result);
            f_close(&file);
            f_unlink(file_name);
            return false;
        }
        total += count;
    }

    result = f_close(&file);
    if (result != FR_OK) {
        printf("Could not finish %s: FatFs error %d\n", file_name, (int)result);
        return false;
    }
    if (total == 0) {
        printf("Camera had no picture data to save\n");
        f_unlink(file_name);
        return false;
    }

    next_number++;
    if (name != NULL) {
        memcpy(name, file_name, sizeof(file_name));
    }
    if (size != NULL) {
        *size = total;
    }
    return true;
}
