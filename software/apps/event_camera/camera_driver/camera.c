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
#define CAM_CAPTURE_TIMEOUT_MS 5000
#define CAM_CONTROL_TIMEOUT_MS 3000
#define CAM_SENSOR_STATE_REG   0x44
#define CAM_CAPTURE_DONE_MASK  0x04

static ArducamCamera camera;
static bool camera_initialized = false;
static bool capture_timed_out = false;
static bool control_timed_out = false;
static struct CameraOperations camera_operations;

// Bound the SDK's wait for sensor configuration writes to finish. Latch a failure
// so initialization can return an error rather than continuing with partial settings.
static void camWaitForIdle(ArducamCamera *cam) {
    if (control_timed_out) return;
    uint8_t status = 0;
    for (uint32_t elapsed = 0; elapsed < CAM_CONTROL_TIMEOUT_MS; elapsed++) {
        status = camera_operations.readReg(cam, CAM_SENSOR_STATE_REG);
        if ((status & 0x03) == 0x02) return;
        nrf_delay_ms(1);
    }
    control_timed_out = true;
    printf("Camera configuration timed out (status 0x%02x)\n", status);
}

// Replace the SDK's unbounded capture wait so a failed frame reports an error
// instead of leaving startup stuck on the blue waiting screen forever.
static void camCaptureWithTimeout(ArducamCamera *cam) {
    cam->receivedLength = 0;
    cam->totalLength = 0;
    cam->burstFirstFlag = 0;
    capture_timed_out = false;
    if (control_timed_out) {
        capture_timed_out = true;
        return;
    }
    camera_operations.clearFifoFlag(cam);
    camera_operations.startCapture(cam);

    uint8_t status = 0;
    for (uint32_t elapsed = 0; elapsed < CAM_CAPTURE_TIMEOUT_MS; elapsed++) {
        status = camera_operations.readReg(cam, CAM_SENSOR_STATE_REG);
        if (status & CAM_CAPTURE_DONE_MASK) {
            cam->receivedLength = camera_operations.readFifoLength(cam);
            cam->totalLength = cam->receivedLength;
            return;
        }
        nrf_delay_ms(1);
    }

    capture_timed_out = true;
    printf("Camera capture timed out (sensor 0x%02x, status 0x%02x)\n",
           cam->cameraId, status);
    printf("Camera state: frames=%u, power=0x%02x, FIFO=%lu bytes\n",
           camera_operations.readReg(cam, 0x01), camera_operations.readReg(cam, 0x02),
           (unsigned long)camera_operations.readFifoLength(cam));
}

// Check writes as well as reads; a readable sensor ID alone cannot validate MOSI.
static bool camCheckSpi(void) {
    uint8_t original = camera_operations.readReg(&camera, 0x00);
    const uint8_t patterns[] = {0x55, 0xaa};
    for (unsigned i = 0; i < sizeof(patterns); i++) {
        camera_operations.writeReg(&camera, 0x00, patterns[i]);
        uint8_t actual = camera_operations.readReg(&camera, 0x00);
        if (actual != patterns[i]) {
            camera_operations.writeReg(&camera, 0x00, original);
            printf("Camera SPI test failed: wrote 0x%02x, read 0x%02x\n", patterns[i], actual);
            return false;
        }
    }
    camera_operations.writeReg(&camera, 0x00, original);
    printf("Camera SPI read/write test passed\n");
    return true;
}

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

// Capture and drain throwaway frames so exposure can settle and the FIFO is
// empty before the next capture. Stop immediately if a frame fails to complete.
static bool camWarmUp(void) {
    uint8_t discard[64];
    nrf_delay_ms(CAM_SETTLE_DELAY_MS);
    for (int i = 0; i < CAM_WARMUP_FRAMES; i++) {
        if (takePicture(&camera, CAM_CAPTURE_MODE, CAM_CAPTURE_FORMAT) != CAM_ERR_SUCCESS ||
            capture_timed_out || camera.totalLength == 0) {
            printf("Camera warm-up failed on frame %d\n", i + 1);
            return false;
        }
        while (readBuff(&camera, discard, sizeof(discard)) > 0) {
            // Discard the warm-up image instead of leaving it in the FIFO.
        }
    }
    return true;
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
    control_timed_out = false;
    // Keep SDK changes local to this camera instance, without editing the SDK.
    camera_operations = *camera.arducamCameraOp;
    camera_operations.setCapture = camCaptureWithTimeout;
    camera_operations.waitI2cIdle = camWaitForIdle;
    camera.arducamCameraOp = &camera_operations;

    if (!camCheckSpi()) {
        return false;
    }

    if (begin(&camera) != CAM_ERR_SUCCESS || control_timed_out) {
        printf("Camera initialization failed\n");
        return false;
    }
    
    printf("Camera sensor ID: 0x%02x\n", camera.cameraId);

    camApplyImageSettings();
    if (control_timed_out) {
        return false;
    }
    if (!camWarmUp()) {
        return false;
    }

    camera_initialized = true;
    return true;
}

bool camTakePicture(void) {
    if (!camera_initialized) {
        printf("Camera must be initialized before capture\n");
        return false;
    }

    if (takePicture(&camera, CAM_CAPTURE_MODE,
                    CAM_CAPTURE_FORMAT) != CAM_ERR_SUCCESS || capture_timed_out) {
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
