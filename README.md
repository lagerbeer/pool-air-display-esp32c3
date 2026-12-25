# Pool + Air Display (ESP32-C3, GC9A01)

One ESP32-C3 that shows pool temperatures from MQTT and local air quality on a
240x240 round GC9A01 display. It also serves the air quality web dashboard and
publishes the air readings to Home Assistant.

It merges two projects: a GC9A01 MQTT pool temperature display and
[air-sensors-ens160-aht21](https://github.com/lagerbeer/air-sensors-ens160-aht21).

## Screens

The display rotates through four screens, 10 seconds each:

| # | Screen | Shows |
|---|--------|-------|
| 1 | Pool Probe 1 | Temperature (color coded), WiFi signal, clock |
| 2 | Pool Probe 2 | Same, for the second probe |
| 3 | Air Quality | AQI (1-5) with rating, temperature, humidity, clock |
| 4 | Gases | eCO2 (ppm) and TVOC (ppb), color coded, clock |

Pool screens show "Linking..." until the first reading arrives. Pool colors are
blue below 70 °F, red from 70 to 79 °F, and green above 79 °F.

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
3. Check the pool settings in [include/config.h](include/config.h):
   - `POOL_TEMP_1_TOPIC` and `POOL_TEMP_2_TOPIC`: topics carrying a plain number
   - `POOL_TOPIC_IS_CELSIUS`: `true` converts readings to °F, `false` leaves them
   - `TIMEZONE`: for the on-screen clock, US Eastern by default
4. Build and flash with `pio run -t upload`, then `pio device monitor` for the log.

If the serial monitor stays blank on a board whose USB port connects straight to
the C3, uncomment the two `ARDUINO_USB_*` flags in `platformio.ini`.

Keep the platform pinned to `espressif32@6.5.0`. Newer versions use an Arduino
core that makes TFT_eSPI 2.5.43 crash on the ESP32-C3.

## Web dashboard and Home Assistant

Open `http://airsensor.local/` or the device's IP for live air readings, 24-hour
charts, and an event log. History is kept in RAM and resets on reboot. The
dashboard covers the air sensor only, not the pool probes.

![Air quality web dashboard](docs/dashboard.png)

Temperature, humidity, dew point, eCO2, TVOC and AQI appear in Home Assistant
through MQTT discovery.

## License

[MIT](LICENSE) © 2026 lagerbeer
