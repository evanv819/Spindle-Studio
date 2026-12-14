# Spindle Studio

A tiny record player for your desk. Spindle turns the current album cover into a spinning vinyl label on a round touchscreen. Swipe to skip a track, pause to watch the record coast to a stop, or let it settle into a desk clock.

**[Build it on a Mac](docs/GETTING_STARTED.md) · [Explore the screens](docs/GALLERY.md) · [Set up Studio](docs/USING_SPINDLE.md) · [Print the Orb](enclosure/README.md)**

| Vinyl | Now playing | Desk clock |
| :---: | :---: | :---: |
| ![Vinyl record with a sunset label, progress ring and battery indicator](docs/vinyl.png) | ![Album art, transport controls and elapsed time](docs/nowplaying.png) | ![Clock with date, weather and Bluetooth status](docs/clock.png) |

*These 412 × 412 previews use the firmware’s LVGL renderer and sample data. The [gallery](docs/GALLERY.md) includes the other layouts, the dashboard and the enclosure.*

## What you need

- **Waveshare ESP32-S3-Touch-LCD-1.46**, the original non-B board with front glass, SPD2010 display and touch, 16 MB flash and 8 MB octal PSRAM. [Board and pin details](docs/BASE.md)
- A USB-C **data** cable and a computer with VS Code and PlatformIO. The walkthrough uses macOS.
- An iPhone for live playback. The offline demo also works on USB power alone after flashing.
- A 2.4 GHz Wi-Fi network for artwork, the dashboard and time sync. Weather is optional.

The phone plays the music through its selected audio output. Spindle reads Now Playing data over Bluetooth LE and sends playback commands back to iOS. A Mac can open the settings dashboard. This firmware has no macOS media bridge, queue browser or Bluetooth audio receiver.

## First run

1. [Download the project ZIP](https://github.com/evanv819/Spindle-Studio/archive/refs/heads/main.zip) and unzip it. Open the folder containing [platformio.ini](platformio.ini) in VS Code.
2. For Wi-Fi, copy [include/secrets.example.h](include/secrets.example.h) to `include/secrets.h` and edit the copy. Git ignores that file. Keep configured firmware binaries private.
3. Leave `SPINDLE_DEMO` at **0** for an iPhone. For a standalone demo, change it to **1** in [include/config.h](include/config.h).
4. In PlatformIO, choose **Project Tasks → spindle → General → Build**, then **Upload**. This replaces the board firmware and writes a partition table. The dashboard and speech model are included.
5. In phone mode, open **Settings → Bluetooth** on the iPhone, select **Spindle** and play a song. Swipe left once for controls, twice for appearance and three times for the Studio pairing page.

New to PlatformIO? The [illustrated setup guide](docs/GETTING_STARTED.md) walks through installation, pairing, the first playback test and recovery if USB upload stalls.

## What happens when the track changes

1. **Bluetooth** supplies title, artist, album, duration, playback state and position through Apple Media Service. The active iPhone app determines which metadata and remote commands work.
2. **Artwork** stays visible for tracks on the same album. Spindle checks its eight-cover cache before looking up a new cover over Wi-Fi. It searches iTunes and Deezer and decodes the JPEG in the background. A plain label appears while it waits. New matches depend on network speed and catalog coverage.
3. **Animation** uses precomputed label positions, so an ordinary turn updates only the center of the record. LVGL runs with two internal DMA buffers. A separate touch task tracks taps and swipes. The default speed is 15 RPM, adjustable from 6 to 24.
4. **Appearance** follows the cover’s colors or one of five fixed palettes. Choose Vinyl, Sleeve or Focus. The board can also listen for “Hi ESP” and a small set of commands when you explicitly enable voice on the touchscreen.

## A dashboard on the board

Open `http://spindle.local/` on the same trusted network and enter the six digits from Spindle’s fourth page. Adjust the record speed, brightness, layout, colors, clock and optional weather. The board serves the page itself over local HTTP.

[![Desktop dashboard with a preview of the record, layout and color settings and desk clock preferences](docs/studio-web.png)](docs/USING_SPINDLE.md)

**Try it without hardware.** Download the project and open [web/index.html](web/index.html) from Finder. The local preview uses a sample song. It works without a server or an account.

## Spindle Orb

<p align="center"><img src="enclosure/views/assembled.png" alt="CAD render of the cream Spindle Orb with a charcoal tilt stand and orange power button" width="430"></p>

The 88 mm enclosure sits in a tilting stand. Two sliding keys hold the internal stack in place, and the halves snap together. The optional battery cradle was modeled for a cell up to 42 × 31.5 × 9.2 mm. The image above is a CAD render.

**Print the [fit ring](enclosure/STL/ring.stl) first.** The ring fit the original glass. The complete print, battery, right-angle plug and button still need physical verification on your hardware. Print **two** copies of the key.

[Print and assembly guide](enclosure/README.md) · [All eight STL files](enclosure/STL) · [Assembly PDF](enclosure/Spindle%20Orb%20-%20Assembly.pdf) · [STEP model](enclosure/Spindle%20Orb.step) · [Clearance report](enclosure/Clearances.md)

## Project map

| Area | Start here |
| --- | --- |
| Board setup and display | [Waveshare drivers](src/waveshare), [board profile](boards), [LVGL configuration](include/lv_conf.h) |
| Firmware | [Main loop](src/main.cpp), [touch](src/touch.cpp), [screens](src/ui/screen.cpp), [media](src/media) |
| Studio | [Board service](src/desk.cpp), [web page](web/index.html), [build scripts](tools) |
| Reproducibility | [Build and test results](docs/TESTING.md), [test sources](tests), [hardware design and third-party notices](docs/BASE.md) |
| Mechanical design | [CadQuery source](enclosure/orb.py), [mesh checks](enclosure/check.py), [solid checks](enclosure/verify.py), [measurements](enclosure/checks) |

Spindle builds on [Waveshare’s LVGL example for the 1.46-inch board](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-1.46/tree/119d787ed8361a0d4764fce58e34b74e658adc66/examples/arduino/examples/LVGL_Arduino). See the [dependency notes](docs/BASE.md#dependencies-and-notices) and [bundled notices](third_party) for credits.
