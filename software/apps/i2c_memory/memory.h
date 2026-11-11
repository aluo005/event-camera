#pragma once

#include "nrf_twi_mngr.h"

// chip address
static const uint8_t EEPROM_24LC32_ADDRESS = 0x50;
void mem_init(const nrf_twi_mngr_t* i2c);
void mem_write(uint16_t addr, uint8_t data);

uint8_t mem_read(uint16_t addr);