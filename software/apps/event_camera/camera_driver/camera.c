#include "camera.h"

#include <stdio.h>
#include "microbit_v2.h"

static ArducamCamera camera;
static bool camera_initialized = false;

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
    
    camera_initialized = true;
    printf("Camera sensor ID: 0x%02x\n", camera.cameraId);
    return true;
}

bool camTakePicture(void) {
    if (!camera_initialized) {
        printf("Camera must be initialized before capture\n");
        return false;
    }

    if (takePicture(&camera, CAM_IMAGE_MODE_QVGA,
                    CAM_IMAGE_PIX_FMT_JPG) != CAM_ERR_SUCCESS) {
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