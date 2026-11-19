#include <stdint.h>
#include <stdio.h>

#include "Nrf52Hal.h"
#include "nrf_gpio.h"
#include "nrf_delay.h"
#include "nrfx_spim.h"
#include "microbit_v2.h"

static const nrfx_spim_t spim = NRFX_SPIM_INSTANCE(2);

static bool spi_initialized = false;

void arducamSpiBegin(void)
{
    if (spi_initialized) {
        return;
    }

    nrfx_spim_config_t config = NRFX_SPIM_DEFAULT_CONFIG;

    config.sck_pin   = EDGE_P13;
    config.mosi_pin  = EDGE_P15;
    config.miso_pin  = EDGE_P14;
    config.ss_pin    = NRFX_SPIM_PIN_NOT_USED;

    config.frequency = NRF_SPIM_FREQ_4M;
    config.mode      = NRF_SPIM_MODE_0;
    config.bit_order = NRF_SPIM_BIT_ORDER_MSB_FIRST;

    // NULL event handler means blocking transfers.
    nrfx_err_t err = nrfx_spim_init(
        &spim,
        &config,
        NULL,
        NULL
    );

    if (err != NRFX_SUCCESS) {
        printf("Arducam SPI init failed: %lu\n",
               (unsigned long)err);
        return;
    }

    spi_initialized = true;
}

uint8_t arducamSpiTransfer(uint8_t value)
{
    if (!spi_initialized) {
        return 0;
    }

    uint8_t tx = value;
    uint8_t rx = 0;

    nrfx_spim_xfer_desc_t transfer =
        NRFX_SPIM_XFER_TRX(&tx, 1, &rx, 1);

    nrfx_err_t err = nrfx_spim_xfer(
        &spim,
        &transfer,
        0
    );

    if (err != NRFX_SUCCESS) {
        printf("Arducam SPI transfer failed: %lu\n",
               (unsigned long)err);
        return 0;
    }

    return rx;
}

void arducamCsOutputMode(int pin)
{
    nrf_gpio_cfg_output(pin);
    nrf_gpio_pin_set(pin);
}

void arducamSpiCsPinLow(int pin)
{
    nrf_gpio_pin_clear(pin);
}

void arducamSpiCsPinHigh(int pin)
{
    nrf_gpio_pin_set(pin);
}

void arducamDelayMs(uint32_t ms)
{
    nrf_delay_ms(ms);
}

void arducamDelayUs(uint32_t us)
{
    nrf_delay_us(us);
}
