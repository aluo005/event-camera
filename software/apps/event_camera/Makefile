PROJECT_NAME = $(shell basename "$(realpath ./)")

# Configurations
NRF_IC = nrf52833
SDK_VERSION = 16
SOFTDEVICE_MODEL = blank

# Path to base of nRF52x-base repo
NRF_BASE_DIR = ../../nrf52x-base/

# Arducam Mega SDK
ARDUCAM_DIR = ../../Arducam_Mega/src/Arducam

# Application sources
APP_HEADER_PATHS += .
APP_SOURCE_PATHS += .
APP_SOURCES = $(notdir $(wildcard ./*.c))
APP_HEADER_PATHS += ./camera_driver
APP_SOURCE_PATHS += ./camera_driver
APP_SOURCES += camera.c
APP_HEADER_PATHS += ./uart_driver
APP_SOURCE_PATHS += ./uart_driver
APP_SOURCES += uart.c

# Arducam SDK sources
APP_HEADER_PATHS += $(ARDUCAM_DIR)
APP_SOURCE_PATHS += $(ARDUCAM_DIR)
APP_SOURCES += ArducamCamera.c

# Select custom Nordic nRF52 HAL
CFLAGS += -DARDUCAM_NRF52_NATIVE

# Board configuration
include ../../boards/microbit_v2/Board.mk
$(info CFLAGS=$(CFLAGS))
# Base build system
include $(NRF_BASE_DIR)/make/AppMakefile.mk
