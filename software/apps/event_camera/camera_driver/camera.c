#include "camera.h"

#include <stdio.h>
#include "nrf_delay.h"
#include "microbit_v2.h"

// The sensor's auto-exposure and auto-white-balance start from defaults after
// the reset in begin(). Capturing right away gives a dark, green image, so give
// them time and a few throwaway frames to adjust before the first real capture.
#define CAM_SETTLE_DELAY_MS   1000
#define CAM_WARMUP_FRAMES     5
#define CAM_CAPTURE_MODE      CAM_IMAGE_MODE_QVGA
#define CAM_CAPTURE_FORMAT    CAM_IMAGE_PIX_FMT_JPG

static ArducamCamera camera;
static bool camera_initialized = false;

// Set color and exposure explicitly instead of relying on post-reset defaults.
static void camApplyImageSettings(void) {
    setAutoExposure(&camera, 1);
    setAutoISOSensitive(&camera, 1);
    setAutoWhiteBalance(&camera, 1);
    setAutoWhiteBalanceMode(&camera, CAM_WHITE_BALANCE_MODE_DEFAULT);  // auto
    setColorEffect(&camera, CAM_COLOR_FX_NONE);
    setSaturation(&camera, CAM_STAURATION_LEVEL_DEFAULT);
    setBrightness(&camera, CAM_BRIGHTNESS_LEVEL_DEFAULT);
    setContrast(&camera, CAM_CONTRAST_LEVEL_DEFAULT);
    setImageQuality(&camera, HIGH_QUALITY);
}

// Capture and discard frames so exposure and white balance can converge.
// Each capture overwrites the camera's FIFO, so the frames never need reading.
static void camWarmUp(void) {
    nrf_delay_ms(CAM_SETTLE_DELAY_MS);
    for (int i = 0; i < CAM_WARMUP_FRAMES; i++) {
        takePicture(&camera, CAM_CAPTURE_MODE, CAM_CAPTURE_FORMAT);
    }
}

bool camInit(void) {
    if (camera_initialized) {
        return true;
    }

    camera = createArducamCamera(EDGE_P16);
    // The SDK constructor does not initialize these capture-state fields.
    camera.lowPowerMode = 0;
    camera.totalLength = 0;
    camera.receivedLength = 0;

    if (begin(&camera) != CAM_ERR_SUCCESS) {
        printf("Camera initialization failed\n");
        return false;
    }
    
    printf("Camera sensor ID: 0x%02x\n", camera.cameraId);

    camApplyImageSettings();
    camWarmUp();

    camera_initialized = true;
    return true;
}

bool camTakePicture(void) {
    if (!camera_initialized) {
        printf("Camera must be initialized before capture\n");
        return false;
    }

    if (takePicture(&camera, CAM_CAPTURE_MODE,
                    CAM_CAPTURE_FORMAT) != CAM_ERR_SUCCESS) {
        printf("Camera capture failed\n");
        return false;
    }

    printf("Camera FIFO length: %lu bytes\n", (unsigned long)camera.totalLength);
    return camera.totalLength > 0;
}

uint32_t camReadPicture(uint8_t *buffer, uint32_t length) {
    if (!camera_initialized || buffer == NULL || length == 0) {
        return 0;
    }

    return readBuff(&camera, buffer, length);
}

uint32_t camLength(void) {
    return camera.totalLength;
}