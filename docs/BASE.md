# Hardware base and design

The starting point was [Waveshare's LVGL_Arduino example for ESP32-S3-Touch-LCD-1.46](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-1.46/tree/119d787ed8361a0d4764fce58e34b74e658adc66/examples/arduino/examples/LVGL_Arduino), commit `119d787ed8361a0d4764fce58e34b74e658adc66`. The project includes those board sources under `src/waveshare/` so the first build does not depend on a moving Waveshare branch.

## Board

| Function | Configuration |
| --- | --- |
| Target | Local PlatformIO board `boards/spindle-146.json`, Arduino variant `waveshare_esp32_s3_touch_lcd_146`, ESP32-S3 at 240 MHz |
| Memory | 16 MB QIO flash at 80 MHz, 8 MB octal PSRAM, `qio_opi`, `boards/spindle-sr.csv` |
| SPD2010 LCD | 412 × 412 RGB565, SPI2 mode 3, quad data, 40 MHz, CS 21, SCK 40, D0–D3 on 46/45/42/41 |
| TE and backlight | TE GPIO 18 left as an input. PWM backlight GPIO 5. No wait for TE, so check for tearing on the panel. |
| I²C | SDA 11, SCL 10, TCA9554 at 0x20, touch at 0x53, falling-edge INT on GPIO 4 |
| Reset and power | EXIO1 resets touch, EXIO2 resets LCD. PWR GPIO 6 and latch GPIO 7 use the vendor battery logic. |

The [manufacturer's board documentation](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.46) covers multiple mechanical variants. This build targets the non-B unit. Voice uses the [Waveshare microphone example](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-1.46/blob/119d787ed8361a0d4764fce58e34b74e658adc66/examples/arduino/examples/LVGL_Arduino/MIC_MSM.cpp) pins and 16 kHz stereo input. The worker feeds one channel to WakeNet and English MultiNet. The microphone stays off until enabled.

## Changes to the example

- The vendor's `esp_lcd_spd2010.c` and `.h` are unchanged, including the panel initialization table. Their SHA-256 hashes are `50a37cb6ccdb6d29dec51459b92c0b55f7c4581351e7b567c7d22d77cfe8d721` and `7d1b304f4a06a9add4293c97eb8c6cc4e12a599699df4fc744c783566213097c`. The I²C and PWR files are also unchanged.
- `Display_SPD2010` keeps Waveshare's reset, bus, panel, backlight and window functions. Spindle drops the startup color test, checks initialization failures, leaves TE as input, sizes a transaction for a draw buffer and connects the end-of-color callback. Each aligned LVGL window uses one panel draw call. The native RGB565 buffer is byte-swapped for the wire.
- `LVGL_Driver` retains the four-pixel X alignment, 2 ms tick and LVGL 8 display registration. It uses two 412 × 24 buffers of 19,776 bytes each allocated with internal and DMA capabilities. Full refresh is off. The GUI can draw the next part while the panel consumes the previous one. A semaphore signals DMA completion. LVGL's wait callback consumes it before releasing the buffer. The ISR counts the last successful transfer of each refresh. Spin fps counts only those refreshes carrying an updated rotation on the main page.
- `Touch_SPD2010` keeps the vendor's register transactions, BIOS/CPU startup, report decoding, FIFO clearing and EXIO1 reset. Changes add short-read and packet-size checks, limit the remaining-packet loop, retry the optional firmware ID and wake a task on INT. `TCA9554PWR` initializes the read fallback byte. The dedicated core 0 task calls the vendor's `tp_read_data` directly to see contact weight and errors. It also polls after 8 ms without INT, shortening that to 5 ms during contact. A zero-weight release is immediate, with a 38 ms missing-report fallback. Only the UI consumes timestamped points. The task never waits for drawing.
- The new UI runs on core 1. Left/right movement updates page positions directly. A release eases to the chosen page in 75–125 ms depending on remaining travel. Swipe motion cancels a pending button press. Control diameters are 78, 92 and 78 px with 17 px gaps. A stationary 850 ms hold on the record changes themes.

## Rendering and media

The record is rotationally symmetric except for the label. The green-to-black background and rim lighting are computed at startup and on theme changes. A dithered bitmap softens banding on the RGB565 panel. While loading, LVGL rotates a small paper-label print. Once the artwork worker has decoded a JPEG it prepares 36 opaque RGB565 rotations of the 188 × 188 label in PSRAM (2,544,768 bytes). Quarter turns use tiled transposes and a half turn uses a reverse copy. One scratch buffer covers all 144 orientations. The gradient outside the symmetric center stays still. A 4-second turn at 15 RPM gives 36 possible frame changes per second. Use Studio for speed adjustments. The initial value comes from include/tuning.h. The motor integrates elapsed time, ramps up in 360 ms and coasts for up to 1.1 seconds. An aligned dirty rectangle covers just the label for an ordinary rotation. Progress, page motion and metadata may invalidate other areas.

The [Apple Media Service protocol](https://developer.apple.com/library/archive/documentation/CoreBluetooth/Reference/AppleMediaService_Reference/Specification/Specification.html) and [attribute tables](https://developer.apple.com/library/archive/documentation/CoreBluetooth/Reference/AppleMediaService_Reference/Appendix/Appendix.html) define the command and playback formats. Spindle advertises a 128-bit AMS solicitation, requests an encrypted bonded link and uses a GATT client on the incoming peripheral connection. The Bluetooth worker subscribes to service changes, remote command availability, player playback info and track metadata. It requests full truncated attributes, keeps up to 191 UTF-8 bytes per field and derives the current position from elapsed time and playback rate. The fonts include Latin, extended Latin and a Cyrillic range. Other scripts and emoji may show missing glyphs.

Two core 0 tasks handle the artwork. One groups AMS fields for 65 ms, checks eight recent decoded covers and prepares rotations. The other starts Wi-Fi and time sync during pairing, then uses HTTPS with the ESP certificate bundle. It remembers the last successful 2.4 GHz channel number to speed up future joins. An outstanding network request cannot hold up a cached cover. The network task requests at most five matches, compares artist and album or track, tries a 200 px iTunes JPEG and falls back to Deezer’s medium cover. Deezer gets the first search during the iTunes cooldown. It also tries a title search when the album fails. The first frame is published before the remaining orientations are generated in successive passes. JSON is capped at 48 KiB and JPEG data at 192 KiB. The JPEG decoder accepts baseline and progressive data up to 512 × 512 and produces an upright 116 px thumbnail plus the record label. Decoding and rotation preparation use PSRAM. The UI detaches old images before cache reuse. A generation number prevents a late result from replacing a newer selection. There is no persistent artwork cache.

## Studio

- The [Waveshare BAT_Driver source](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-1.46/blob/119d787ed8361a0d4764fce58e34b74e658adc66/examples/arduino/examples/LVGL_Arduino/BAT_Driver.cpp) and [pin definition](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-1.46/blob/119d787ed8361a0d4764fce58e34b74e658adc66/examples/arduino/examples/LVGL_Arduino/BAT_Driver.h) use GPIO 8, a 3× divider and 0.990476 correction. Studio uses the same formula and an approximate single-cell discharge curve in `src/studio.h`.
- The clock numerals use a subset of the same LVGL Montserrat Medium font at 92 px. The original demo album design is generated in `src/media/sample.h`. Album accent extraction clusters hues from a subsample of the existing 116 px thumbnail.
- The local app lives in `web/index.html`. PlatformIO runs `tools/page.py` to gzip it into the firmware. The ESP-IDF HTTP server runs on core 0. It uses snapshots and a settings queue, keeping all LVGL calls on core 1. The cover endpoint serves a separate RGB565 thumbnail. Weather runs in the existing network worker between artwork jobs. No audio or Wi-Fi credentials are exposed by the app.
- Studio uses Open-Meteo forecast and geocoding data when a city is configured. See [Open-Meteo](https://open-meteo.com/) and [GeoNames](https://www.geonames.org/) for attribution. The device sends no weather request until a location is set.

## Dependencies and notices

- PlatformIO downloads pioarduino 53.03.11 with Arduino-ESP32 3.1.1, LVGL 8.3.10, NimBLE-Arduino 2.6.0 and ArduinoJson 7.4.2 as pinned in `platformio.ini`.
- The Waveshare files retain their upstream notices, including the Espressif panel driver's [Apache 2.0 license](../third_party/Apache-2.0.txt). The example wrappers are attributed to Waveshare above.
- [stb_image.h](https://github.com/nothings/stb/blob/21866938dc8288aec83f31bb02e655a0d3847cd7/stb_image.h) is vendored with its license. Only its JPEG code is enabled.
- [LVGL license](../third_party/LVGL-MIT.txt). The additional 18 and 26 px fonts come from LVGL 8.3.10's Montserrat Medium TTF using lv_font_conv 1.5.3. Each generated C file gives the conversion flags. See the [SIL Open Font License](../third_party/Montserrat-OFL.txt).
