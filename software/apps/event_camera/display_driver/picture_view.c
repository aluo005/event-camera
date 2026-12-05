#include "picture_view.h"

#include <stdint.h>
#include <stdio.h>

#include "ff.h"
#include "st7735.h"
#include "tjpgd.h"

// Working memory for the decoder. TJpgDec needs about 3.5 KB at this setting.
#define DECODER_POOL_SIZE 4096

// TJpgDec can shrink by a power of two while decoding: 1/1, 1/2, 1/4 or 1/8.
#define MAX_SCALE 3

// State shared with the decoder's callbacks.
typedef struct {
    FIL file;
    int16_t x_offset;  // where the picture's top-left corner goes on screen
    int16_t y_offset;
} view_t;

// Decoder input: read bytes from the file, or skip them when buffer is NULL.
static size_t read_input(JDEC *decoder, uint8_t *buffer, size_t length) {
    view_t *view = (view_t *)decoder->device;

    if (buffer == NULL) {
        FRESULT result = f_lseek(&view->file, f_tell(&view->file) + length);
        return result == FR_OK ? length : 0;
    }

    UINT read = 0;
    if (f_read(&view->file, buffer, length, &read) != FR_OK) {
        return 0;
    }
    return read;
}

// Decoder output: one decoded block of RGB565 pixels and where it belongs.
static int draw_output(JDEC *decoder, void *bitmap, JRECT *rect) {
    view_t *view = (view_t *)decoder->device;

    st7735_draw_pixels(view->x_offset + (int16_t)rect->left,
                       view->y_offset + (int16_t)rect->top,
                       (int16_t)(rect->right - rect->left + 1),
                       (int16_t)(rect->bottom - rect->top + 1),
                       (const uint16_t *)bitmap);
    return 1;  // keep decoding
}

bool pictureShow(const char *name) {
    static view_t view;
    static uint8_t pool[DECODER_POOL_SIZE];
    static JDEC decoder;

    FRESULT opened = f_open(&view.file, name, FA_READ);
    if (opened != FR_OK) {
        printf("Could not open %s: FatFs error %d\n", name, (int)opened);
        return false;
    }

    JRESULT result = jd_prepare(&decoder, read_input, pool, sizeof(pool), &view);
    if (result != JDR_OK) {
        printf("Could not read %s as a JPEG: TJpgDec error %d\n", name,
               (int)result);
        f_close(&view.file);
        return false;
    }

    // Pick the smallest reduction that makes the picture fit the screen.
    uint8_t scale = 0;
    while (scale < MAX_SCALE && ((decoder.width >> scale) > ST7735_WIDTH ||
                                 (decoder.height >> scale) > ST7735_HEIGHT)) {
        scale++;
    }
    int16_t width = (int16_t)(decoder.width >> scale);
    int16_t height = (int16_t)(decoder.height >> scale);

    // Center the picture. Anything still too large is cropped evenly.
    view.x_offset = (int16_t)((ST7735_WIDTH - width) / 2);
    view.y_offset = (int16_t)((ST7735_HEIGHT - height) / 2);
    if (width < ST7735_WIDTH || height < ST7735_HEIGHT) {
        st7735_fill_screen(ST7735_BLACK);
    }

    result = jd_decomp(&decoder, draw_output, scale);
    f_close(&view.file);

    if (result != JDR_OK) {
        printf("Could not decode %s: TJpgDec error %d\n", name, (int)result);
        return false;
    }
    return true;
}
