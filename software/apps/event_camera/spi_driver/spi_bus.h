#pragma once

// Shared SPI bus (SPIM2) for the Arducam, the microSD card and the screen.
//
// This module owns the SPI peripheral. Device drivers control their own chip
// select pin and call spi_bus_set_freq() before each transaction, because each
// device runs at a different clock speed. Transfers are blocking.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nrf_spim.h"

// Drive every chip select high, then start the SPI peripheral.
// Safe to call more than once. Returns false if the peripheral fails to start.
bool spi_bus_init(void);

// Change the clock speed. Only call between transactions.
void spi_bus_set_freq(nrf_spim_frequency_t frequency);

// Choose which pin the bus reads from (PIN_SPI_MISO for the camera,
// PIN_SD_MISO for the SD card). Only call between transactions, with every
// chip select high.
void spi_bus_use_miso(uint32_t miso_pin);

// Send one byte and return the byte received during the same 8 clocks.
uint8_t spi_bus_transfer(uint8_t value);

// Send a block. Received bytes are discarded.
void spi_bus_write(const uint8_t *data, size_t length);

// Receive a block. MOSI stays high (0xFF) while reading.
void spi_bus_read(uint8_t *data, size_t length);
