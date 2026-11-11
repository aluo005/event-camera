#pragma once

#include "nrf_twi_mngr.h"

// chip address
static const uint8_t EEPROM_24LC32_ADDRESS = 0x50;

void mem_write(uint16_t addr, uint8_t data);

