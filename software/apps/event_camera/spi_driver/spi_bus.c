#include "spi_bus.h"

#include <stdio.h>
#include <string.h>

#include "nrf_gpio.h"
#include "nrfx_spim.h"

#include "pins.h"

// Largest single DMA transfer. Longer blocks are split into chunks.
#define SPI_BUS_MAX_CHUNK 4096

static const nrfx_spim_t spim = NRFX_SPIM_INSTANCE(2);
static bool initialized = false;
static uint32_t current_miso = PIN_SPI_MISO;

static void cs_idle_high(uint32_t pin) {
    // Set the level before enabling the output so the pin never glitches low.
    nrf_gpio_pin_set(pin);
    nrf_gpio_cfg_output(pin);
}

bool spi_bus_init(void) {
    if (initialized) {
        return true;
    }

    // Every device must be deselected before the first clock edge.
    cs_idle_high(PIN_CAM_CS);
    cs_idle_high(PIN_SD_CS);
    cs_idle_high(PIN_TFT_CS);

    nrfx_spim_config_t config = NRFX_SPIM_DEFAULT_CONFIG;
    config.sck_pin   = PIN_SPI_SCK;
    config.mosi_pin  = PIN_SPI_MOSI;
    config.miso_pin  = PIN_SPI_MISO;
    config.ss_pin    = NRFX_SPIM_PIN_NOT_USED;
    config.frequency = NRF_SPIM_FREQ_4M;
    config.mode      = NRF_SPIM_MODE_0;
    config.bit_order = NRF_SPIM_BIT_ORDER_MSB_FIRST;
    config.orc       = 0xFF;  // byte sent on MOSI during receive-only transfers

    // NULL event handler means blocking transfers.
    nrfx_err_t err = nrfx_spim_init(&spim, &config, NULL, NULL);
    if (err != NRFX_SUCCESS) {
        printf("SPI bus init failed: %lu\n", (unsigned long)err);
        return false;
    }

    // Both MISO lines should read high whenever nothing drives them. The
    // driver's default is a pull-down, so switch the pins to pull-ups.
    nrf_gpio_cfg_input(PIN_SPI_MISO, NRF_GPIO_PIN_PULLUP);
    nrf_gpio_cfg_input(PIN_SD_MISO, NRF_GPIO_PIN_PULLUP);
    current_miso = PIN_SPI_MISO;

    initialized = true;
    return true;
}

void spi_bus_set_freq(nrf_spim_frequency_t frequency) {
    if (initialized) {
        nrf_spim_frequency_set(spim.p_reg, frequency);
    }
}

void spi_bus_use_miso(uint32_t miso_pin) {
    if (!initialized || miso_pin == current_miso) {
        return;
    }
    // Pin selections may only change while the peripheral is disabled.
    nrf_spim_disable(spim.p_reg);
    nrf_spim_pins_set(spim.p_reg, PIN_SPI_SCK, PIN_SPI_MOSI, miso_pin);
    nrf_spim_enable(spim.p_reg);
    current_miso = miso_pin;
}

uint8_t spi_bus_transfer(uint8_t value) {
    if (!initialized) {
        return 0xFF;
    }

    uint8_t tx = value;
    uint8_t rx = 0xFF;
    nrfx_spim_xfer_desc_t xfer = NRFX_SPIM_XFER_TRX(&tx, 1, &rx, 1);
    if (nrfx_spim_xfer(&spim, &xfer, 0) != NRFX_SUCCESS) {
        return 0xFF;
    }
    return rx;
}

void spi_bus_write(const uint8_t *data, size_t length) {
    if (!initialized || data == NULL) {
        return;
    }

    // DMA can only read from RAM. Constant data stored in flash is copied
    // through a small stack buffer first.
    bool in_ram = nrfx_is_in_ram(data);
    uint8_t copy[32];

    while (length > 0) {
        size_t chunk = length;
        const uint8_t *source = data;
        if (in_ram) {
            if (chunk > SPI_BUS_MAX_CHUNK) {
                chunk = SPI_BUS_MAX_CHUNK;
            }
        } else {
            if (chunk > sizeof(copy)) {
                chunk = sizeof(copy);
            }
            memcpy(copy, data, chunk);
            source = copy;
        }

        nrfx_spim_xfer_desc_t xfer = NRFX_SPIM_XFER_TX(source, chunk);
        if (nrfx_spim_xfer(&spim, &xfer, 0) != NRFX_SUCCESS) {
            return;
        }
        data += chunk;
        length -= chunk;
    }
}

void spi_bus_read(uint8_t *data, size_t length) {
    if (!initialized || data == NULL) {
        return;
    }

    while (length > 0) {
        size_t chunk = length > SPI_BUS_MAX_CHUNK ? SPI_BUS_MAX_CHUNK : length;
        nrfx_spim_xfer_desc_t xfer = NRFX_SPIM_XFER_RX(data, chunk);
        if (nrfx_spim_xfer(&spim, &xfer, 0) != NRFX_SUCCESS) {
            memset(data, 0xFF, length);
            return;
        }
        data += chunk;
        length -= chunk;
    }
}
