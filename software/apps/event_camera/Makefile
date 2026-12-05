PROJECT_NAME = $(shell basename "$(realpath ./)")

# Configurations
NRF_IC = nrf52833
SDK_VERSION = 16
SOFTDEVICE_MODEL = blank

# Path to base of nRF52x-base repo
NRF_BASE_DIR = ../../nrf52x-base/

# Arducam Mega SDK
ARDUCAM_DIR = ../../Arducam_Mega/src/Arducam

# Firmware sources and headers, grouped by device or responsibility.
APP_DIRS = . ./camera_driver ./uart_driver ./spi_driver ./storage_driver ./display_driver
APP_HEADER_PATHS += $(APP_DIRS) ./config
APP_SOURCE_PATHS += $(APP_DIRS)
APP_SOURCES := $(notdir $(foreach dir,$(APP_DIRS),$(wildcard $(dir)/*.c)))

# Prefer our display driver over the SDK's unrelated file with the same name.
vpath st7735.c ./display_driver

# Arducam SDK sources
APP_HEADER_PATHS += $(ARDUCAM_DIR)
APP_SOURCE_PATHS += $(ARDUCAM_DIR)
APP_SOURCES += ArducamCamera.c

# FatFs (from the nRF5 SDK). Disk access is in sd_diskio.c.
APP_SOURCES += ff.c

# TJpgDec JPEG decoder (ChaN), used to show pictures on the screen
APP_HEADER_PATHS += ./display_driver/tjpgd
APP_SOURCE_PATHS += ./display_driver/tjpgd
APP_SOURCES += tjpgd.c

# Select custom Nordic nRF52 HAL
CFLAGS += -DARDUCAM_NRF52_NATIVE

# Edge pins P8 and P9 are the chip's NFC antenna pins. Use them as normal GPIO.
CFLAGS += -DCONFIG_NFCT_PINS_AS_GPIOS

# Board configuration
include ../../boards/microbit_v2/Board.mk
$(info CFLAGS=$(CFLAGS))
# Base build system
include $(NRF_BASE_DIR)/make/AppMakefile.mk
