# Pool + Air Display (ESP32-C3, GC9A01)

One ESP32-C3 that shows pool temperatures from MQTT and local air quality on a
240x240 round GC9A01 display. It also serves the air quality web dashboard and
publishes the air readings to Home Assistant.

It merges two projects: a GC9A01 MQTT temperature display with a web page and
[air-sensors-ens160-aht21](https://github.com/lagerbeer/air-sensors-ens160-aht21).

## Display screens

The display rotates through four screens, 10 seconds each:

| # | Screen | Shows |
|---|--------|-------|
| 1 | MQTT sensors | First half of your sensor list |
| 2 | MQTT sensors | Second half |
| 3 | Air Quality | AQI (1-5) with rating, temperature, humidity |
| 4 | Gases | eCO2 (ppm) and TVOC (ppb), color coded |

With two sensors, each MQTT screen shows one in large digits. With up to five,
each screen shows two or three. With only one sensor, screen 2 is skipped.
Temperatures are blue below 70 °F, red from 70 to 79 °F, and green above 79 °F.

## Web pages

Both are served by the same device, at its IP or `http://pool-air.local`:

| Address | Page |
|---|---|
| `/` | Air quality: live readings, 24-hour charts, event log |
| `/mqtt` | Pool monitor: current MQTT temperatures, add and delete sensors |

Sensors added on `/mqtt` (up to five) are saved in flash and survive a reboot.
The yellow LIVE badge marks the ones on the display right now. Choose
whether each sensor sends °C or °F when you add it, or tap its "sends" button to
switch later. Temperatures are always shown in °F. Neither page has a password, so keep the device on a trusted network.

![Air quality web dashboard](docs/dashboard.png)

## Wiring

| GC9A01 display | GPIO | | ENS160 + AHT21 | GPIO |
|---|---|---|---|---|
| SCL / SCLK | 4 | | SDA | **0** |
| BL (backlight) | 5 | | SCL | **1** |
| SDA / MOSI | 6 | | VCC | 3V3 |
| CS | 7 | | GND | GND |
| DC | 8 | | | |
| RST | 9 | | | |

**If you are moving the sensor over from the air sensor project:** it used GPIO
8 and 9, which the display needs. Move SDA to GPIO 0 and SCL to GPIO 1.

Sensor pins are set in [include/config.h](include/config.h), display pins in
[platformio.ini](platformio.ini). The display's "SDA/SCL" labels are SPI, not
I2C, so don't join them to the sensor's SDA/SCL.

## Setup

1. Install [PlatformIO](https://platformio.org/).
2. Copy `include/secrets_example.h` to `include/secrets.h` and fill in your WiFi
   and MQTT details. `secrets.h` is gitignored.
3. Optionally change the first-boot sensors and `TIMEZONE` (US Eastern by default)
   in [include/config.h](include/config.h).
4. Build and flash with `pio run -t upload`, then `pio device monitor` for the log.

The build assumes a board whose USB port connects straight to the C3. If yours has
a separate USB-UART chip and the serial monitor stays blank, remove the two
`ARDUINO_USB_*` flags in `platformio.ini`.

Keep the platform pinned to `espressif32@6.5.0`. Newer versions use an Arduino
core that makes TFT_eSPI 2.5.43 crash on the ESP32-C3.

## Home Assistant

Temperature, humidity, dew point, eCO2, TVOC and AQI appear in Home Assistant
through MQTT discovery. Air history is kept in RAM and resets on reboot.

## Updating over WiFi

1. Set `OTA_PASSWORD` in `include/secrets.h` and flash once over USB.
2. From then on, run `pio run -e ota -t upload`, or in VS Code open the PlatformIO
   sidebar and choose **ota > General > Upload**.

The display shows "Updating..." and the device restarts when it's done. If
`pool-air.local` isn't found, put the device's IP in `upload_port` under
`[env:ota]` in `platformio.ini`. If the upload stalls after "Sending invitation",
allow Python through the Windows firewall: the device connects back to the PC.

## License

[MIT](LICENSE) © 2026 lagerbeer
