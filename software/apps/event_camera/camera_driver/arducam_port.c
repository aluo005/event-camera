#include <stdint.h>
#include <stdio.h>

#include "Nrf52Hal.h"
#include "nrf_gpio.h"
#include "nrf_delay.h"
#include "microbit_v2.h"
#include "pins.h"
#include "spi_bus.h"

// The camera shares the SPI bus with the microSD card and the screen, so the
// bus itself lives in spi_bus.c. The other devices run at different clock
// speeds, so the camera's speed is restored each time it is selected.
#define ARDUCAM_SPI_FREQ NRF_SPIM_FREQ_4M

static bool spi_initialized = false;

void arducamSpiBegin(void)
{
    if (spi_initialized) {
        return;
    }

    if (!spi_bus_init()) {
        printf("Arducam SPI init failed\n");
        return;
    }

    spi_initialized = true;
}

uint8_t arducamSpiTransfer(uint8_t value)
{
    if (!spi_initialized) {
        return 0;
    }

    return spi_bus_transfer(value);
}

void arducamCsOutputMode(int pin)
{
    nrf_gpio_pin_set(pin);
    nrf_gpio_cfg_output(pin);
}

void arducamSpiCsPinLow(int pin)
{
    spi_bus_set_freq(ARDUCAM_SPI_FREQ);
    spi_bus_use_miso(PIN_SPI_MISO);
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
