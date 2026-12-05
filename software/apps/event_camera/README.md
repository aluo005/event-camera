# Event camera proof of concept

Flash the micro:bit firmware with `make flash`. From this directory, build and
start the C++ receiver on your computer (macOS or Linux):

```sh
c++ -std=c++17 -Wall -Wextra receiver.cpp -o receiver
./receiver /dev/cu.usbmodem1102
```

Use your board's serial device path (`/dev/ttyACM0` is typical on Linux). If the
argument is omitted, the receiver defaults to `/dev/cu.usbmodem1102`.

Press the micro:bit reset button after the receiver starts listening. The board
captures one 320x240 JPEG and sends it over USB serial at 38400 baud. The transfer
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
