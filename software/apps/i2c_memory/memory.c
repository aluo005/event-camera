#include <stdbool.h>
#include <stdint.h>
#include "memory.h"

// Pointer to an initialized I2C instance to use for transactions
static const nrf_twi_mngr_t* i2c_manager = NULL;

void mem_init(const nrf_twi_mngr_t* i2c) {
    i2c_manager = i2c;
}

static void i2c_write(uint8_t i2c_addr, uint16_t mem_addr, uint8_t data) {
    if (mem_addr > 0x0FFF) return;

    // upper 4 bits of mem_addr shouldn't be used, just going to truncate it
    uint8_t u_mem_addr = (mem_addr >> 8) & 0x0F; 
    uint8_t l_mem_addr = mem_addr & 0xFF;
    uint8_t buf[3] = {
        u_mem_addr,
        l_mem_addr,
        data
    };

    nrf_twi_mngr_transfer_t const write_transfer = NRF_TWI_MNGR_WRITE(i2c_addr, &buf, 3, 0);
    ret_code_t result = nrf_twi_mngr_perform(i2c_manager, NULL, &write_transfer, 1, NULL);
    if (result != NRF_SUCCESS) {
    // Likely error codes:
    //  NRF_ERROR_INTERNAL            (0x0003) - something is wrong with the driver itself
    //  NRF_ERROR_INVALID_ADDR        (0x0010) - buffer passed was in Flash instead of RAM
    //  NRF_ERROR_BUSY                (0x0011) - driver was busy with another transfer still
    //  NRF_ERROR_DRV_TWI_ERR_OVERRUN (0x8200) - data was overwritten during the transaction
    //  NRF_ERROR_DRV_TWI_ERR_ANACK   (0x8201) - i2c device did not acknowledge its address
    //  NRF_ERROR_DRV_TWI_ERR_DNACK   (0x8202) - i2c device did not acknowledge a data byte
    printf("I2C transaction failed! Error: %lX\n", result);
  }
}

static uint8_t i2c_read(uint8_t i2c_addr, uint16_t mem_addr){
    if (mem_addr > 0x0FFF) return 0;

    uint8_t read_value = 0;
    uint8_t u_mem_addr = (mem_addr >> 8) & 0x0F; 
    uint8_t l_mem_addr = mem_addr & 0xFF;
    uint8_t buf[2] = {
        u_mem_addr,
        l_mem_addr,
    };

    nrf_twi_mngr_transfer_t const read_transfer[] = {
    NRF_TWI_MNGR_WRITE(i2c_addr, buf, 2, 1),
    NRF_TWI_MNGR_READ(i2c_addr, &read_value, 1, 0)
  };

  ret_code_t result = nrf_twi_mngr_perform(i2c_manager, NULL, read_transfer, 2, NULL);
  if (result != NRF_SUCCESS) {
    // Likely error codes:
    //  NRF_ERROR_INTERNAL            (0x0003) - something is wrong with the driver itself
    //  NRF_ERROR_INVALID_ADDR        (0x0010) - buffer passed was in Flash instead of RAM
    //  NRF_ERROR_BUSY                (0x0011) - driver was busy with another transfer still
    //  NRF_ERROR_DRV_TWI_ERR_OVERRUN (0x8200) - data was overwritten during the transaction
    //  NRF_ERROR_DRV_TWI_ERR_ANACK   (0x8201) - i2c device did not acknowledge its address
    //  NRF_ERROR_DRV_TWI_ERR_DNACK   (0x8202) - i2c device did not acknowledge a data byte
    printf("I2C transaction failed! Error: %lX\n", result);
  }
  return read_value;
}

void mem_write(uint16_t addr, uint8_t data) {
    i2c_write(EEPROM_24LC32_ADDRESS, addr, data);
}

uint8_t mem_read(uint16_t addr) {
    return i2c_read(EEPROM_24LC32_ADDRESS, addr);
}

