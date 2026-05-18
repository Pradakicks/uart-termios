# uart-termios

Tiny Linux serial-port demo: opens a TTY with `termios`, sends a
PING, prints whatever comes back until the line is quiet.

## Build
```
make
```

## Run
```
./uart-termios                          # /dev/ttyUSB0, 115200, 2s
./uart-termios /dev/ttyS0 9600
./uart-termios /dev/ttyUSB0 115200 5000
```

Supported baud: 9600, 19200, 38400, 57600, 115200, 230400.

If you get a permission error, add yourself to `dialout`:
```
sudo usermod -aG dialout $USER
```

To try it without hardware, use `socat` to make a pair of virtual
serial ports and read one while the program writes to the other.
