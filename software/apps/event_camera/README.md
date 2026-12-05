# Event camera proof of concept

Flash the micro:bit firmware with `make flash`. From this directory, build and
start the C++ receiver on your computer (macOS or Linux):

```sh
c++ -std=c++17 -Wall -Wextra host/receiver.cpp -o receiver
./receiver /dev/cu.usbmodem1102
```

Use your board's serial device path (`/dev/ttyACM0` is typical on Linux). If the
argument is omitted, the receiver defaults to `/dev/cu.usbmodem1102`.

Press the micro:bit reset button after the receiver starts listening. The board
waits one second, initializes and warms up the camera, then captures a 320x240
JPEG. Without an SD card, it sends the JPEG over USB serial at 38400 baud. The transfer
starts with `IMG0`, followed by a four-byte little-endian image length and exactly
that many raw image bytes. Keep diagnostic text outside this header and payload.
The receiver clears queued input when it opens the port, so always reset the board
after the listening message. It can resynchronize to a fresh JPEG header if stale
non-JPEG data from an interrupted capture arrives first.

The receiver handles headers and images split across serial reads, ignores startup
text, and stops when the advertised number of bytes arrives. It checks JPEG
start/end markers and writes the bytes in binary mode to `photos/capture_1.jpg`,
then `capture_2.jpg`, and so on, skipping existing names. The `photos/` folder is
created in the current working directory. If the FIFO payload includes padding,
the receiver saves only the bytes between the JPEG markers. If no complete JPEG
is found, it reports an error. The receiver prints the saved path.
Incomplete transfers time out after 30 seconds without incoming data and are not
saved. No external libraries are required.

## SD card, screen and motion trigger

The Arducam, the microSD slot and the ILI9341 screen (Adafruit 3.2" TFT
breakout) share one SPI bus. Pin assignments are in `config/pins.h`:

| Signal | micro:bit pin | Connects to |
|---|---|---|
| SCK / MOSI / MISO | P13 / P15 / P14 | Arducam, and screen CLK / MOSI / MISO |
| Camera chip select | P16 | Arducam CS |
| Screen chip select | P0 | screen board CS |
| Screen data/command | P1 | screen board D/C |
| SD chip select | P2 | screen board Card CS |
| Screen reset | P8 | screen board RST |
| Motion sensor | P12 | PIR OUT |
| Power | 3V3 / GND | Arducam, screen board and PIR |

The screen board ships in 8-bit parallel mode. Close the IM1, IM2 and IM3
solder jumpers on its back to switch it to SPI, and leave IM0 open. Power the
screen board from its 3-5V pin and leave Lite unconnected (backlight on).
Connect every board's ground to the micro:bit's GND.

The firmware takes one picture at startup, then one each time the PIR output
goes high or button A is pressed. With a FAT32 card inserted, pictures are
saved as `IMG00001.JPG`, `IMG00002.JPG`, and so on. Without a card, each picture
is sent over serial in the `IMG0` binary format for `receiver`.

After each save, the picture is read back from the card and shown on the
screen at full size (320x240). Otherwise the screen shows a solid status color:
blue while waiting, yellow while capturing, red after an error. The JPEG
decoder is TJpgDec by ChaN, in `display_driver/tjpgd/`.

## File organization

| Folder | Contents |
|---|---|
| `camera_driver/` | Camera capture and Arducam hardware interface |
| `uart_driver/` | Binary serial transmission |
| `spi_driver/` | Shared SPI bus |
| `storage_driver/` | SD-card access and photo storage |
| `display_driver/` | Screen driver, picture display, and TJpgDec decoder |
| `config/` | Board pin assignments |
| `host/` | Computer-side JPEG receiver |
| `photos/` | Captures saved by the receiver (ignored by Git) |

`main.c` coordinates the firmware. Run build and receiver commands from this
application directory so captured photos continue to be saved in `photos/`.
