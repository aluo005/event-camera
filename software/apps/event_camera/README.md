# Event camera proof of concept

Flash the micro:bit firmware with `make flash`. From this directory, build and
start the C++ receiver on your computer (macOS or Linux):

```sh
c++ -std=c++17 -Wall -Wextra host/receiver.cpp -o receiver
./receiver /dev/cu.usbmodem102
```

Use your board's serial device path (`/dev/ttyACM0` is typical on Linux). If the
argument is omitted, the receiver defaults to `/dev/cu.usbmodem1102`.

On reset, the board waits one second, initializes and warms up the camera, then
captures a 320x240 JPEG, saves it to the SD card, then reads that saved file back
and displays it on the screen. The startup capture requires a usable SD card.
To use the computer receiver without a card, start the receiver and press button A
or trigger motion after startup. That capture is sent over USB serial at 38400
baud; restart the receiver before each new photo. The transfer
starts with `IMG0`, followed by a four-byte little-endian image length and exactly
that many raw image bytes. Keep diagnostic text outside this header and payload.
The receiver clears queued input when it opens the port, so trigger the capture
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
Startup messages are shown with a `Board:` prefix. Camera initialization or
capture errors are reported immediately, without waiting for the image timeout.

## SD card, screen and motion trigger

The Arducam, the microSD slot and the ILI9341 screen (Adafruit 3.2" TFT
breakout) share one SPI bus. Pin assignments are in `config/pins.h`:

| Signal | micro:bit pin | Connects to |
|---|---|---|
| SCK / MOSI | P13 / P15 | Arducam, and screen CLK / MOSI |
| Camera MISO | P14 | Arducam MISO only |
| SD MISO | P9 | screen board MISO (its SD slot does not release a shared MISO line) |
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

The firmware captures one picture after every reset, then on each motion or
button A trigger. With a FAT32 card inserted, it saves files as `PIC00001.JPG`,
`PIC00002.JPG`, and so on (not `IMG`, because the receiver would mistake
that name in the log for the `IMG0` image header). Each saved JPEG is reopened from the SD card and shown
on the screen at 320x240. The photo remains visible until the next capture.
Blue means waiting, yellow means capturing, and red indicates an error.
Without a usable card, startup reports an error; button and motion captures can
still be sent to the computer using the binary `IMG0` format.

### Camera capture timeouts

Camera warm-up stops with an error if a frame does not finish within five
seconds, instead of hanging before the startup capture. The serial output reports the sensor ID, status,
and FIFO length. A successful SPI test with a zero-byte capture means register
communication works but the camera has not produced a frame.

Check the combined power requirements of the camera, display/backlight, and SD
card. The [micro:bit power guidance](https://tech.microbit.org/hardware/power-supply/)
recommends an external supply for loads above 190 mA on V2. When using a separate
regulated supply suitable for the modules, connect its ground to micro:bit GND
and remove the modules' power connection to the micro:bit 3V pin. A power issue
must be confirmed by measuring the supply or retesting with adequate external power.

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

## Citations
AI was used to help code commenting (mostly header files), code cleanup, write README
`sd_diskio.c` used AI generation to aid low-level sd driver work
`tft` files used AI for code clean-up and wrote init and draw_pixels functions
`receiver.cpp` AI was used to heavily debug, read data, and save to file system
`camera` AI was used for debug purposes (camWaitForIdle, camCaptureWithTimeout, camCheckSpi)
