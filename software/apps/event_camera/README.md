# Event camera proof of concept

Flash the micro:bit firmware with `make flash`. Build and start the C++ receiver
on your computer (macOS or Linux):

```sh
c++ -std=c++17 -Wall -Wextra save_picture.cpp -o save_picture
./save_picture
```

Press the micro:bit reset button after the receiver starts listening. The board
captures one 320x240 JPEG and sends it over USB serial at 38400 baud. The receiver
prints the path to the temporary `.jpg` file. Use `open PATH` on macOS to view it.
Copy it elsewhere to keep it permanently.

If automatic serial port selection is ambiguous, specify the device:

```sh
./save_picture --port /dev/cu.usbmodem102
```

The receiver checks the transmitted byte count and extracts the JPEG between its
start/end markers. If there is padding, it also saves the complete transfer to a
temporary `.bin` file. Invalid JPEG captures are saved as `.bin` files with
diagnostics. No Python environment or external libraries are required.

## SD card, screen and motion trigger

The Arducam, the microSD slot and the ST7735R screen (Adafruit #358) share one
SPI bus. Pin assignments are in `pins.h`:

| Signal | micro:bit pin | Connects to |
|---|---|---|
| SCK / MOSI / MISO | P13 / P15 / P14 | Arducam and #358 |
| Camera chip select | P16 | Arducam CS |
| SD chip select | P12 | #358 CARD_CS |
| Screen chip select | P8 | #358 TFT_CS |
| Screen data/command | P9 | #358 D/C |
| Screen reset | P2 | #358 RESET |
| Motion sensor | P1 | PIR output |

Power the Arducam and the #358 from a separate 5 V supply, not the micro:bit's
3V pin, and connect the grounds together. Tie the #358's LITE pin to VCC.

The firmware takes one picture at startup, then one each time the PIR output
goes high or button A is pressed. With a FAT32 card inserted, pictures are
saved as `IMG00001.JPG`, `IMG00002.JPG`, and so on. Without a card, each picture
is sent over serial for `save_picture`, as before.

After each save, the picture is read back from the card and shown on the
screen at half size (160x120). Otherwise the screen shows a solid status color:
blue while waiting, yellow while capturing, red after an error. The JPEG
decoder is TJpgDec by ChaN, in `tjpgd/`.
