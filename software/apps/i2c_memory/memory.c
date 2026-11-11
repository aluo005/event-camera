#include <stdbool.h>
#include <stdint.h>

#include "memory.h"

static void i2c_write(uint8_t i2c_addr, uint16_t mem_addr, uint8_t data) {
    // upper 4 bits of mem_addr shouldn't be used, just going to truncate it
    uint8_t u_mem_addr = (mem_addr >> 8) & 0x0F; 
    uint8_t l_mem_addr = mem_addr & 0xFF;
    uint8_t buf[2] = {
        0xA0,
        u_mem_addr,
        l_mem_addr,
        data
    };

    
}