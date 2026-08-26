# C64 Ultimate ⇄ CYD Companion Panel

Firmware for a Sunton **ESP32-8048S043C** ("CYD", 4.3" 800×480 capacitive touch,
ESP32-S3, 16MB flash / 8MB PSRAM, microSD, USB-C) that acts as a Wi-Fi
companion touchscreen for a **Commodore 64 Ultimate / 1541 Ultimate**, talking
to it over its built-in network REST API.

## Features (v1)

- **Home** — Wi-Fi and Ultimate connection status, live drive status
  (`GET /v1/drives`, polled every 3s), and quick-action buttons: Reset, Menu,
  Pause, Resume, Power Off.
- **Files** — browse `.d64/.g64/.d71/.g71/.d81/.prg/.crt/.sid` files on the
  board's own microSD card and mount/run/play them on the Ultimate. Files are
  streamed directly from the SD card as the HTTP POST body (the Ultimate has
  no directory-listing API, so browsing happens on the CYD's own storage).
- **Settings** — Wi-Fi SSID/password and Ultimate hostname/IP + optional
  `X-Password`, persisted in NVS flash.

Not built yet (candidates for a v2): live menu-screen mirroring, virtual
joystick/keyboard input, C64 memory read/write tools, OTA updates.

## Hardware

Board: Sunton **ESP32-8048S043C** (ESP32-S3, RGB parallel 800×480 IPS,
GT911 capacitive touch, microSD over SPI). Pinout (from the board vendor's
reference, also encoded in the `esp32_smartdisplay` board profile used by
this project, so you normally don't need to touch these):

| Function | Pins |
|---|---|
| RGB565 data | R: 8,3,46,9,1  G: 5,6,7,15,16,4  B: 45,48,47,21,14 |
| RGB control | HSYNC 39, VSYNC 41, DE 40, PCLK 42 |
| Backlight | GPIO 2 |
| GT911 touch (I2C) | SDA 19, SCL 20, RST 38, INT 18 (needs R17 solder-bridge for hw interrupt; firmware polls, so this is optional) |
| microSD (SPI) | CS 10, MOSI 11, SCK 12, MISO 13 |
| USB-C (UART0) | TX 43, RX 44 |

## Software stack

- PlatformIO, `framework = arduino`, `board = esp32-8048S043C`
- [`esp32_smartdisplay`](https://github.com/rzeldent/esp32-smartdisplay) —
  handles RGB panel init, GT911 touch driver, and LVGL glue for this board
- LVGL v9.1 (config pinned in `include/lv_conf.h`, copied from the library's
  demo project) for the UI
- `WiFi.h` / `HTTPClient.h` for the REST calls; `SD.h` for the file browser;
  `Preferences.h` (NVS) for settings; `ArduinoJson` for parsing `/v1/*` JSON
  responses

## Ultimate REST API notes

Base URL is `http://<ultimate-ip>/v1/...`, JSON responses. If a network
password is set on the Ultimate (firmware 3.12+), every request needs an
`X-Password: <password>` header — set this in the Settings screen. Reference:
[GideonZ/1541u-documentation](https://github.com/GideonZ/1541u-documentation).

Endpoints used by this firmware:

- `PUT /v1/machine:reset|menu_button|pause|resume|poweroff`
- `GET /v1/info`, `GET /v1/drives`
- `POST /v1/drives/<a|b>:mount?type=<ext>&mode=readwrite` (disk image bytes as body)
- `POST /v1/runners:run_prg` / `:load_prg` (PRG bytes as body)
- `POST /v1/runners:run_crt` (CRT bytes as body)
- `POST /v1/runners:sidplay` (SID bytes as body)

## Build & flash

The `boards/esp32-8048S043C.json` file in this repo (from
[rzeldent/platformio-espressif32-sunton](https://github.com/rzeldent/platformio-espressif32-sunton))
defines the custom board ID; PlatformIO picks it up automatically from the
project's `boards/` directory, no manual setup needed.

```sh
pio run                    # compile
pio run -t upload          # flash over USB-C
pio device monitor         # serial monitor (115200 baud)
```

First boot: open the **Settings** tab, enter your Wi-Fi credentials and the
Ultimate's hostname/IP (and network password if you've set one), tap **Save**.
Put disk/program files on the microSD card and use the **Files** tab to mount
or run them.

## Known limitations

- Networking runs on the LVGL/UI thread (matches the `esp32_smartdisplay`
  demo's own single-threaded loop pattern). A status poll or a file upload
  briefly blocks touch input while it's in flight. Moving REST calls to a
  separate FreeRTOS task (with the library's LVGL mutex) would fix this if it
  becomes annoying in practice.
- The GT911 `INT` line isn't wired to a GPIO on stock boards, so touch is
  polled rather than interrupt-driven; this is the same tradeoff the
  `esp32_smartdisplay` library itself documents for this board.


Hardware: 
ESP32-S3R8,
16MB QIO flash, 
8MB OPI PSRAM, 
800x480 IPS RGB panel, 
GT911 touch, 
CH340 USB-serial.


CORRECT PIN MAPPING:

RGB Display: 
DE=40, 
VSYNC=41, 
HSYNC=39, 
PCLK=42, 
R0=45, 
R1=48, 
R2=47, 
R3=21, 
R4=14, 
G0=5, 
G1=6, 
G2=7, 
G3=15, 
G4=16, 
G5=4, 
B0=8, 
B1=3, 
B2=46, 
B3=9, 
B4=1, 
Backlight=2


GT911 Touch (THIS is what nobody documents correctly):
SDA = GPIO 19
SCL = GPIO 20
RST = GPIO 38
INT = GPIO 18
I2C Address = 0x5D

EXPANSION HEADER PINOUT:
UART1, USB, GND, 3.3V, IO17, IO18, SPI (IO10, IO11, IO12, IO13)
IO17 is the only fully free GPIO
IO11-13 are shared with the TF/SD card slot -available if you skip SD
IO10 is the SD card CS

For more outputs, add a PCF8574 I2C expander on the touch I2C bus (IO19/IO20) for 8 extra channels

COMMON PITFALLS:
GT911 INT pin must be held LOW during reset to lock I2C address 0x5D
Clear GT911 status register (0x814E) after every read or it stops reporting
In PlatformIO set BOTH board_build.flash_size=16MB AND board_upload.flash_size=16MB or you get a boot loop

PLATFORMIO SETUP:
Board: freenove_esp32_s3_wroom
Library: moononournation/GFX Library for Arduino @ 1.4.7 (pin this version)

Display timing: polarity=0, 
front_porch=8, 
pulse_width=4, 
back_porch=8, 
pclk_active_neg=1, 
pixel_clock=16MHz

Build flags: -DBOARD_HAS_PSRAM -DARDUINO_USB_MODE=0 -DARDUINO_USB_CDC_ON_BOOT=0
This is NOT an ILI9485. It's an RGB parallel panel using the ESP32-S3's built-in LCD peripheral. 

The Arduino_ESP32RGBPanel class in GFX Library for Arduino handles it. Programs fine via CH340 USB at 921600 baud.