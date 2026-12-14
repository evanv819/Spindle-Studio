# Verification

## Spindle Studio

The following PlatformIO builds passed on the Mac. Static RAM excludes dynamic memory and task stacks.

| Build | Static RAM | App flash |
| --- | ---: | ---: |
| Configured phone | 68,972 B | 2,228,996 B |
| Phone, Wi-Fi placeholders | 65,020 B | 1,952,148 B |
| Offline demo | 58,980 B | 1,758,552 B |

- The gzip payload in the configured firmware matched `web/index.html`. The placeholder and offline configurations compile out the unused network path.
- The sanitized Mac test passed for four pages, ten settings targets, all 18 theme and layout combinations, 144 orientations, fixed-angle copy and transpose, album colors, idle timer rollover, battery conversion and variable speed. An ordinary rotation still invalidated 35,344 pixels. Rendering uses a simulated round panel. Firmware-only transitions and ADC reads are untested on silicon.
- Sample iTunes and Deezer responses from the Mac decoded with the same JPEG code as firmware. Separate Mac requests to Open-Meteo geocoding and current weather for Madrid returned the expected data fields.
- The HTML preview and a simulated device API passed Chromium tests at 1250, 390 and 320 px widths. Checks covered code rejection and pairing, thumbnail data, edits, location selection, save confirmation and disconnect. To repeat, install playwright-core outside the firmware and run `node tests/dashboard.cjs` from the project root with NODE_PATH pointing to its node_modules and CHROME pointing to the browser executable. The script regenerates dashboard screenshots.

The builder reported that Studio worked on the original display. The publication checks used a fresh placeholder build, the Mac test harness and simulated dashboard endpoints. They did not flash the board or measure sustained Studio frame rates. The hardware timings below belong to the older Green build.

### Repeat the checks

From the project root, run these commands in a PlatformIO terminal with Apple command-line developer tools installed.

```sh
pio run
tools/test-mac.sh
```

For the optional dashboard checks, use Node.js and a local Chromium executable. Set the browser path in the last command to your installed browser. The test writes three new dashboard images in `docs/`, so use a disposable checkout if preserving those files.

```sh
mkdir -p .pio/dashboard
npm install --prefix .pio/dashboard playwright-core
NODE_PATH="$PWD/.pio/dashboard/node_modules" CHROME="/Applications/Google Chrome.app/Contents/MacOS/Google Chrome" node tests/dashboard.cjs
```

The [Orb assembly guide](../enclosure/README.md#files-and-regeneration) covers the mechanical tests. A repeat run of `check.py` and `verify.py` against the supplied STLs reproduced all checked-in measurement tables.

### Checks to run on a physical Studio unit

1. Compare battery percentage and volts on battery and USB. Verify the voltage scale against your own meter if available. USB power and load changes affect this estimate.
2. Check actual display smoothness and touch while covers are downloading. Select Album color, try tracks with contrasting artwork, then select a fixed swatch.
3. Open the fourth page, test local name and IP pairing from a second device, save a change and confirm persistence after reboot.
4. Try a 15-second idle delay, pause music and check the clock. Verify time zone, tap wake, playback wake, weather and behavior with a temporary Wi-Fi outage.
5. If using optional voice, check its memory headroom and recognition with Bluetooth, Wi-Fi and the dashboard running. The microphone stays off at boot.

## Earlier build notes

### Customize and voice revision

The Mac tests passed under AddressSanitizer and UndefinedBehaviorSanitizer for all 15 appearance combinations, nine settings targets, swipe cancellation, 144 angles and partial refresh. The configured phone build used 66,164 bytes static RAM and 2,096,396 bytes app flash. PlatformIO includes the checked speech model at 0x990000. The parsed table has two 4,864 KiB application slots and a 3 MiB model partition.

Hardware checks outstanding include mic input, speech accuracy, stability and spin fps with both radios and voice active. The measurements below apply only to the earlier Green build.

### Green build history

PlatformIO Core 6.2.0 cross-compiled the ESP32-S3 project in release mode. The phone build used the configured local project, while the demo check used dummy Wi-Fi settings in a separate copy. The archive ships with the placeholders and phone mode selected.

| Build | Static RAM reported | App flash reported | Result |
| --- | ---: | ---: | --- |
| Phone, Wi-Fi placeholders | 34,900 B | 989,664 B | Passed |
| Phone, Wi-Fi configured | 55,516 B | 1,723,296 B | Passed |
| Offline demo | 24,276 B | 753,108 B | Passed |
| Demo with Wi-Fi configured | 49,436 B | 1,527,084 B | Passed |

The partition parser verified two 6,400 KiB application slots and no model partition. The configured phone build links the ESP certificate bundle. Static RAM figures exclude dynamic heap, task stacks, DMA buffers and artwork allocations. They cannot establish runtime memory headroom.

The host tests used the same model, gesture logic, search code, JPEG decoder, rotation generator and LVGL screens as the board project. AddressSanitizer and UndefinedBehaviorSanitizer were enabled for the live artwork run. Results included the following.

- Simulated AMS attribute parsing, position extrapolation, pause, duration clamping, malformed input and UTF-8 boundary handling passed.
- The motor advanced one turn every 4,000 ms at speed. Simulated pause brought it to rest and the timer rollover test passed.
- Simulated touches checked all three buttons, their gaps, page position while held, drag cancellation of a control, and record-only theme selection.
- Live Mac HTTPS requests to iTunes Search and Deezer for Daft Punk's *Random Access Memories* returned usable results. The firmware decoder read an 8,906-byte JPEG at 200 × 200 and a 9,913-byte JPEG at 250 × 250. Both were scaled. Mac networking was used for transport.
- Cache tests passed for eviction, same-album reuse and restored image equality.
- All 144 test-pattern orientations were generated. An ordinary LVGL cover rotation submitted 35,344 pixels out of 169,744 (20.8%). A repeated idle render submitted zero pixels. This measures transfer area. Frame rate requires separate timing.

To repeat, build the PlatformIO project first, then run the following in a Mac terminal in the Spindle directory. These optional developer checks need the Apple command-line developer tools. The network test also uses Python 3 and curl.

```sh
tools/test-mac.sh
SANITIZE=1 tools/test-art-mac.sh
```

The second command requests the public sample album and artwork from both services. It deletes those responses afterward. If a provider changes the sample result or limits access, that test may fail. The offline test writes PPM framebuffers inside `.pio/host`. The preview files in this project are PNG conversions of those framebuffers with a round mask. They use the original test design.

### Green build measurements on the connected Waveshare 1.46

The board reported 8 MiB of PSRAM and two 24-line DMA buffers. An early upload halted on a single I²C address probe. The revised startup check reads a TCA9554 register with bounded retries. Subsequent boots passed on the first attempt. After the temporary offline demo, the configured phone firmware was flashed again and the upload hashes verified.

| Test | Observed result |
| --- | --- |
| Steady offline playback at 15 RPM | 36.0 spin fps in two consecutive three-second intervals |
| Repeat cover in the scripted offline demo | 80 ms |
| Repeat cover in phone mode | 75 ms |
| New cover shortly after boot in phone mode | 13.74 s and 14.03 s on two runs |

Cover times run from receipt of the relevant metadata to the first frame being ready for LVGL. They exclude any delay before the phone sends metadata and the time for the panel to display the frame. On the 14.03 s run, Wi-Fi took 14.69 s from the start of the join, which began before the metadata arrived. After time sync, iTunes took 661 ms and returned no match. Deezer took 1,056 ms, JPEG transfer took 606 ms and decoding took about 110 ms. The remaining rotations took 458 ms after the first frame was ready. Network times vary. Restarting clears the eight-cover cache.

The phone was paused during these observations. The log also showed ignored malformed AMS playback updates and a return to a plain label without a new network lookup. The log does not record track text, so the exact metadata at that point is unknown. The firmware needs an artist and either an album or a title to start a search. Sustained frame rate during live phone playback, physical swipe feel, panel appearance and end-to-end playback buttons still need hands-on validation.

## Further checks on a physical unit

1. On USB, confirm the display starts after several cold boots. Look for the PSRAM size, correct colors and orientation. Check for horizontal seams or tearing during a swipe. Test battery latch operation separately if using a battery.
2. With `SPINDLE_DEMO 1` and blank Wi-Fi settings, time ten turns. Check at least three intervals of `spin fps` after startup. The target is at least 25 during sustained playback. Check pause deceleration and restart.
3. Try short taps near both edges of each control, drags starting on a control, slow drags and quick flicks. Check long presses on the record and the playback page. Confirm theme persistence after a restart.
4. With demo mode and Wi-Fi configured, check the actual clock sync, certificate validation, JPEG decode, cache preparation, free memory and behavior during rapid skips. Try an unavailable network and verify the plain label and touch remain usable.
5. With demo mode off, test actual iOS pairing, disconnect/reconnect, Metrolist metadata, lock-screen playback, command handling and position after seeking. Check other apps when a field is missing.
6. With BLE and Wi-Fi active together, check sustained frame rate, radio coexistence and stability through multiple track changes. Save serial logs if any reset or significant pause occurs. Do not share Wi-Fi credentials or configured binaries.
