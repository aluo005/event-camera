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
