// FatFs disk access for a microSD card in SPI mode on the shared SPI bus.
//
// Implements the five functions FatFs needs (declared in diskio.h). The command
// flow follows the generic SPI example published by FatFs's author (ChaN).
//
// Bus sharing: every operation ends with sd_deselect(), which raises the card's
// chip select and then clocks out one 0xFF byte. The card only releases MISO
// after those eight clocks, so the camera can be selected right afterwards.

#include <stdbool.h>
#include <stdint.h>

#include "nrf_delay.h"
#include "nrf_gpio.h"

#include "diskio.h"
#include "pins.h"
#include "spi_bus.h"

// Cards must be identified at 400 kHz or less, then may run faster.
#define SD_FREQ_INIT NRF_SPIM_FREQ_250K
#define SD_FREQ_DATA NRF_SPIM_FREQ_4M

#define SD_SECTOR_SIZE 512

// SD commands. ACMDs have bit 7 set and are sent as CMD55 + the command.
#define CMD0   (0)          // GO_IDLE_STATE
#define CMD1   (1)          // SEND_OP_COND (MMC)
#define ACMD41 (0x80 + 41)  // SEND_OP_COND (SD)
#define CMD8   (8)          // SEND_IF_COND
#define CMD9   (9)          // SEND_CSD
#define CMD12  (12)         // STOP_TRANSMISSION
#define CMD16  (16)         // SET_BLOCKLEN
#define CMD17  (17)         // READ_SINGLE_BLOCK
#define CMD18  (18)         // READ_MULTIPLE_BLOCK
#define ACMD23 (0x80 + 23)  // SET_WR_BLK_ERASE_COUNT
#define CMD24  (24)         // WRITE_BLOCK
#define CMD25  (25)         // WRITE_MULTIPLE_BLOCK
#define CMD55  (55)         // APP_CMD
#define CMD58  (58)         // READ_OCR

// Card types
#define CT_MMC   0x01
#define CT_SD1   0x02
#define CT_SD2   0x04
#define CT_BLOCK 0x08  // addressed by block number (SDHC/SDXC), not by byte

static DSTATUS disk_state = STA_NOINIT;
static uint8_t card_type = 0;
static nrf_spim_frequency_t sd_freq = SD_FREQ_INIT;

// Wait until the card stops signalling busy. Returns false on timeout.
static bool sd_wait_ready(uint32_t timeout_ms) {
    for (uint32_t i = 0; i < timeout_ms * 10; i++) {
        if (spi_bus_transfer(0xFF) == 0xFF) {
            return true;
        }
        nrf_delay_us(100);
    }
    return false;
}

// Release the card and give it eight clocks to let go of MISO.
static void sd_deselect(void) {
    nrf_gpio_pin_set(PIN_SD_CS);
    spi_bus_transfer(0xFF);
}

// Select the card. With must_be_ready, fails if the card stays busy.
static bool sd_select(bool must_be_ready) {
    spi_bus_set_freq(sd_freq);
    spi_bus_use_miso(PIN_SD_MISO);
    nrf_gpio_pin_clear(PIN_SD_CS);
    spi_bus_transfer(0xFF);
    if (!must_be_ready || sd_wait_ready(500)) {
        return true;
    }
    sd_deselect();
    return false;
}

// Receive one data block (preceded by a start token, followed by a CRC).
static bool sd_receive_block(uint8_t *buffer, uint32_t length) {
    uint8_t token = 0xFF;
    for (uint32_t i = 0; i < 2000; i++) {  // up to about 200 ms
        token = spi_bus_transfer(0xFF);
        if (token != 0xFF) {
            break;
        }
        nrf_delay_us(100);
    }
    if (token != 0xFE) {
        return false;
    }

    spi_bus_read(buffer, length);
    spi_bus_transfer(0xFF);  // discard CRC
    spi_bus_transfer(0xFF);
    return true;
}

// Send one 512-byte data block, or the stop token (0xFD) with no data.
static bool sd_send_block(const uint8_t *buffer, uint8_t token) {
    if (!sd_wait_ready(500)) {
        return false;
    }

    spi_bus_transfer(token);
    if (token != 0xFD) {
        spi_bus_write(buffer, SD_SECTOR_SIZE);
        spi_bus_transfer(0xFF);  // dummy CRC
        spi_bus_transfer(0xFF);
        if ((spi_bus_transfer(0xFF) & 0x1F) != 0x05) {  // data accepted?
            return false;
        }
    }
    return true;
}

// Send a command and return its R1 response (bit 7 set means no response).
// Leaves the card selected so the caller can exchange data.
static uint8_t sd_command(uint8_t cmd, uint32_t arg) {
    if (cmd & 0x80) {  // ACMD: send CMD55 first
        cmd &= 0x7F;
        uint8_t response = sd_command(CMD55, 0);
        if (response > 1) {
            return response;
        }
    }

    // Start a fresh transaction, except when stopping a multi-block read.
    if (cmd != CMD12) {
        sd_deselect();
        // Before CMD0 the card is not in SPI mode yet and cannot report ready.
        if (!sd_select(cmd != CMD0)) {
            return 0xFF;
        }
    }

    uint8_t crc = 0x01;  // dummy CRC + stop bit
    if (cmd == CMD0) {
        crc = 0x95;  // valid CRC for CMD0(0)
    } else if (cmd == CMD8) {
        crc = 0x87;  // valid CRC for CMD8(0x1AA)
    }

    uint8_t packet[6] = {
        (uint8_t)(0x40 | cmd),
        (uint8_t)(arg >> 24),
        (uint8_t)(arg >> 16),
        (uint8_t)(arg >> 8),
        (uint8_t)arg,
        crc,
    };
    spi_bus_write(packet, sizeof(packet));

    if (cmd == CMD12) {
        spi_bus_transfer(0xFF);  // skip the stuff byte after CMD12
    }

    uint8_t response;
    uint8_t attempts = 10;
    do {
        response = spi_bus_transfer(0xFF);
    } while ((response & 0x80) && --attempts);
    return response;
}

DSTATUS disk_status(BYTE pdrv) {
    if (pdrv != 0) {
        return STA_NOINIT;
    }
    return disk_state;
}

DSTATUS disk_initialize(BYTE pdrv) {
    if (pdrv != 0) {
        return STA_NOINIT;
    }

    disk_state = STA_NOINIT;
    card_type = 0;
    if (!spi_bus_init()) {
        return disk_state;
    }

    // Wake the card: at least 74 clocks with chip select and MOSI high.
    sd_freq = SD_FREQ_INIT;
    spi_bus_set_freq(sd_freq);
    spi_bus_use_miso(PIN_SD_MISO);
    nrf_gpio_pin_set(PIN_SD_CS);
    for (int i = 0; i < 10; i++) {
        spi_bus_transfer(0xFF);
    }

    // Put the card into SPI mode. Some cards need a few attempts.
    uint8_t response = 0xFF;
    for (int i = 0; i < 10 && response != 1; i++) {
        response = sd_command(CMD0, 0);
        if (response != 1) {
            nrf_delay_ms(10);
        }
    }

    uint8_t type = 0;
    uint8_t ocr[4];
    if (response == 1) {
        if (sd_command(CMD8, 0x1AA) == 1) {
            // SD version 2 or later
            spi_bus_read(ocr, sizeof(ocr));
            if (ocr[2] == 0x01 && ocr[3] == 0xAA) {  // card accepts 2.7-3.6 V
                // Leave the idle state, announcing support for high capacity.
                uint32_t tries = 1000;
                while (tries && sd_command(ACMD41, 1UL << 30) != 0) {
                    nrf_delay_ms(1);
                    tries--;
                }
                if (tries && sd_command(CMD58, 0) == 0) {
                    spi_bus_read(ocr, sizeof(ocr));
                    type = (ocr[0] & 0x40) ? (CT_SD2 | CT_BLOCK) : CT_SD2;
                }
            }
        } else {
            // SD version 1 or MMC
            uint8_t init_cmd;
            if (sd_command(ACMD41, 0) <= 1) {
                type = CT_SD1;
                init_cmd = ACMD41;
            } else {
                type = CT_MMC;
                init_cmd = CMD1;
            }
            uint32_t tries = 1000;
            while (tries && sd_command(init_cmd, 0) != 0) {
                nrf_delay_ms(1);
                tries--;
            }
            if (!tries || sd_command(CMD16, SD_SECTOR_SIZE) != 0) {
                type = 0;
            }
        }
    }

    card_type = type;
    sd_deselect();

    if (type != 0) {
        sd_freq = SD_FREQ_DATA;
        disk_state &= ~STA_NOINIT;
    }
    return disk_state;
}

DRESULT disk_read(BYTE pdrv, BYTE *buff, DWORD sector, UINT count) {
    if (pdrv != 0 || count == 0) {
        return RES_PARERR;
    }
    if (disk_state & STA_NOINIT) {
        return RES_NOTRDY;
    }
    if (!(card_type & CT_BLOCK)) {
        sector *= SD_SECTOR_SIZE;  // older cards are addressed by byte
    }

    if (count == 1) {
        if (sd_command(CMD17, sector) == 0 &&
            sd_receive_block(buff, SD_SECTOR_SIZE)) {
            count = 0;
        }
    } else if (sd_command(CMD18, sector) == 0) {
        do {
            if (!sd_receive_block(buff, SD_SECTOR_SIZE)) {
                break;
            }
            buff += SD_SECTOR_SIZE;
        } while (--count);
        sd_command(CMD12, 0);
    }

    sd_deselect();
    return count ? RES_ERROR : RES_OK;
}

DRESULT disk_write(BYTE pdrv, const BYTE *buff, DWORD sector, UINT count) {
    if (pdrv != 0 || count == 0) {
        return RES_PARERR;
    }
    if (disk_state & STA_NOINIT) {
        return RES_NOTRDY;
    }
    if (!(card_type & CT_BLOCK)) {
        sector *= SD_SECTOR_SIZE;
    }

    if (count == 1) {
        if (sd_command(CMD24, sector) == 0 && sd_send_block(buff, 0xFE)) {
            count = 0;
        }
    } else {
        if (card_type & (CT_SD1 | CT_SD2)) {
            sd_command(ACMD23, count);  // pre-erase hint, speeds up the write
        }
        if (sd_command(CMD25, sector) == 0) {
            do {
                if (!sd_send_block(buff, 0xFC)) {
                    break;
                }
                buff += SD_SECTOR_SIZE;
            } while (--count);
            if (!sd_send_block(NULL, 0xFD)) {  // stop token
                count = 1;
            }
        }
    }

    sd_deselect();
    return count ? RES_ERROR : RES_OK;
}

DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *buff) {
    if (pdrv != 0) {
        return RES_PARERR;
    }
    if (disk_state & STA_NOINIT) {
        return RES_NOTRDY;
    }

    DRESULT result = RES_ERROR;
    uint8_t csd[16];

    switch (cmd) {
    case CTRL_SYNC:
        // Selecting the card waits for any write in progress to finish.
        if (sd_select(true)) {
            result = RES_OK;
        }
        break;

    case GET_SECTOR_COUNT:
        if (sd_command(CMD9, 0) == 0 && sd_receive_block(csd, sizeof(csd))) {
            if ((csd[0] >> 6) == 1) {
                // CSD version 2 (SDHC/SDXC)
                uint32_t c_size = csd[9] + ((uint32_t)csd[8] << 8) +
                                  ((uint32_t)(csd[7] & 63) << 16) + 1;
                *(DWORD *)buff = c_size << 10;
            } else {
                // CSD version 1
                uint8_t n = (csd[5] & 15) + ((csd[10] & 128) >> 7) +
                            ((csd[9] & 3) << 1) + 2;
                uint32_t c_size = (csd[8] >> 6) + ((uint32_t)csd[7] << 2) +
                                  ((uint32_t)(csd[6] & 3) << 10) + 1;
                *(DWORD *)buff = c_size << (n - 9);
            }
            result = RES_OK;
        }
        break;

    case GET_SECTOR_SIZE:
        *(WORD *)buff = SD_SECTOR_SIZE;
        result = RES_OK;
        break;

    case GET_BLOCK_SIZE:
        *(DWORD *)buff = 128;  // erase block size in sectors
        result = RES_OK;
        break;

    default:
        result = RES_PARERR;
        break;
    }

    sd_deselect();
    return result;
}
