# From a bare board to the first song

[Spindle Studio](../README.md) · [Using the display](USING_SPINDLE.md) · [Troubleshooting](#troubleshooting)

This walkthrough uses a Mac, VS Code and a USB data cable. Start with the board out of the case so the BOOT button is easy to reach. USB power is enough for setup.

## 1. Check the board

Look for **Waveshare ESP32-S3-Touch-LCD-1.46** with the round 412 × 412 SPD2010 panel and front glass. The project targets the original non-B board with 16 MB flash and 8 MB octal PSRAM. Compare your board to the [manufacturer’s diagrams](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.46) before flashing.

**Upload replaces the running firmware and writes a partition table.** Keep a copy of anything you need to restore, including custom software or data, before you start.

## 2. Install PlatformIO and open the project

1. Install [Visual Studio Code](https://code.visualstudio.com/) and open it.
2. Press **Shift–Command–X**. Search for **PlatformIO IDE** by PlatformIO, select **Install** and wait for the setup to finish. Reload the window if prompted.
3. [Download Spindle Studio](https://github.com/evanv819/Spindle-Studio/archive/refs/heads/main.zip). Double-click the ZIP in Finder if it did not expand automatically.
4. Choose **File → Open Folder…** in VS Code. Open the extracted **Spindle-Studio-main** folder. You should see `platformio.ini`, `include`, `src` and `web` in the Explorer. If you cloned the project, use the root of your clone.
5. Give PlatformIO time to download its tools and the pinned dependencies. The normal build takes care of LVGL, the dashboard and the speech model.

## 3. Pick a mode

| Goal | Set `SPINDLE_DEMO` in [config.h](../include/config.h) | Wi-Fi |
| --- | :---: | --- |
| Start with a real iPhone | **0** (default) | Configure for covers, Studio and clock |
| Use Bluetooth controls with a plain label | **0** | Leave placeholders |
| Test the screen on USB alone | **1** | Leave placeholders for the sample sunset |
| Test real artwork searches with sample metadata | **1** | Configure |

### Configure Wi-Fi

1. Expand the **include** folder. Click [secrets.example.h](../include/secrets.example.h), press **Command–C**, click the folder, then **Command–V**. Rename the duplicate **secrets.h**. Alternatively, run `cp include/secrets.example.h include/secrets.h` from the project root on a fresh checkout.
2. Open **only the new file** and replace both placeholders with your 2.4 GHz network name and password. Keep the quotation marks. Escape any embedded double quote as `\"` and any backslash as `\\`.
3. Press **Command–S**. Leave the placeholders in the tracked files. If needed, change `SPINDLE_STORE` in `include/config.h` from `"US"` to your two-letter storefront.
4. Check that `include/secrets.h` is absent from VS Code’s Source Control changes. The project ignores this path. A configured binary or a ZIP made from your working folder can still include your credentials. Keep both private.

## 4. Build and upload

1. Connect the board directly to the Mac with a **USB-C data cable**. Accept the macOS accessory prompt if it appears. Close other serial monitors.
2. Click the **PlatformIO** icon on the left. Expand **Project Tasks → spindle → General**. Choose **Build** and wait for **SUCCESS**. The board profile and memory options are already selected.
3. Choose **Upload**. Wait for **SUCCESS** again. The regular USB upload includes the model partition and embedded web page. There is no separate filesystem upload.
4. If asked for a port, choose the new `/dev/cu.usbmodem…` entry. Compare the list with the board plugged in and unplugged if there are several.
5. Choose **Monitor**. It uses **115200 baud**. Look for startup messages and the screen shown below. Close Monitor with **Control–C** before another upload.

If the upload stalls at `Connecting...`, unplug USB and power off the board if the battery keeps it running. Hold **BOOT**, reconnect USB, then release **BOOT** and try **Upload** again. After a download-mode upload, restart with **BOOT released**. Check the board diagram to distinguish BOOT from PWR.

## 5. Play the first song

| Waiting for the phone | Cover ready | One swipe left |
| :---: | :---: | :---: |
| ![Spindle pairing prompt](pair.png) | ![Rotating label with sample artwork](vinyl.png) | ![Transport controls](nowplaying.png) |

1. In phone mode, wait for **Pair Spindle**. Open **Settings → Bluetooth** on your iPhone, tap **Spindle** under Other Devices and accept pairing.
2. Start a song in Metrolist or another app that fills the iPhone’s Lock Screen player. Check that the Lock Screen shows title and artist.
3. Swipe left on Spindle. Try previous, pause, play and next. Swipe right to see the label slow down after pausing and start again after resuming.
4. With Wi-Fi configured, allow time for a first cover lookup. Try another song on the same album to check reuse. Live versions, uploads and remixes can lack a catalog match.
5. Swipe left three times from home and follow [Connect the dashboard](USING_SPINDLE.md#connect-the-dashboard). Bluetooth pairing and the dashboard code are separate.

### Checking the offline demo

With demo mode on and Wi-Fi placeholders unchanged, the label should change to a sunset. The controls operate a simulated player. At the default 15 RPM, ten complete turns take about 40 seconds after spin-up. Watch three intervals of `spin fps` while the record is visible and moving. A low count is normal when another page is visible or playback is stopped.

To switch to your iPhone, set `SPINDLE_DEMO` back to **0**, save the file and repeat the upload.

## Troubleshooting

| What you see | What to check |
| --- | --- |
| No USB port | Try a known data cable, a different port and the BOOT sequence in step 4. In the PlatformIO terminal, `pio device list` lists ports. |
| Black screen | Open Monitor. Look for `[boot]` and `[LCD]`. Confirm the board name ends in 1.46 and the build reports 16 MB flash. A repeated boot error identifies which initialization failed. |
| Touch doesn't track | Set `SPINDLE_TRACE_TOUCH` to `1`, save and upload. Monitor should show down/move coordinates and up. X should increase to the right and Y downward. Turn tracing off for performance tests. |
| Phone can't find it | Confirm demo mode is 0. Disconnect other phones. In iPhone Bluetooth settings forget an older Spindle pairing, restart the board and pair again. The log should eventually show `[AMS] subscribed to track and playback`. |
| Connected, missing data or skips | Compare the Lock Screen with another iOS music app. Look for `[AMS]` subscription or command errors. A sent command confirms a Bluetooth write only. |
| Plain label persists | Read `[art]` for Wi-Fi, time sync, HTTPS, catalog match or JPEG errors. The network must allow DNS, time sync and HTTPS. A captive portal needs a different network. The worker pauses 1 and 3 seconds between attempts. Network calls can take additional time. Test `SPINDLE_DEMO 1` with Wi-Fi configured to use sample metadata with the real download path. |
| Slow animation | Compare three steady `spin fps` readings with the offline demo, during a download, then after `[art] ready`. Record any DMA timeouts and the free internal/PSRAM counts. |

For a manually chosen serial port, add `upload_port = /dev/cu.usbmodem…` and `monitor_port = /dev/cu.usbmodem…` under `[env:spindle]` in `platformio.ini`, replacing the whole example with the actual port. The port may change after a reboot.

| Studio or clock symptom | What to try |
| --- | --- |
| No fourth-page address | Confirm the filename is exactly `include/secrets.h`. Re-upload after editing. Look for `[art] Wi-Fi ready` and `[studio] ready`. |
| Dashboard unreachable | Use the IP shown on the board with `http://`. Put both devices on the same network. Guest isolation can block access. |
| Code rejected | Read the current code from the board. It changes after restart. After six errors, wait 30 seconds. |
| Clock missing | Wait for time sync, pause playback and leave the board untouched for the configured idle delay. |
| Voice error | Check `[voice]` in Monitor. Use the supplied platform and partition file and a normal Upload. Retry after the artwork has loaded. |

## Updating later

Keep your private `include/secrets.h` separately. Open the new project, copy the private file back into its `include` directory, check the demo flag and repeat **Build → Upload**. Use the partition table that ships with this version. If upgrading from an older build, the speech model occupies space formerly used by the second application slot.

For command-line builds, open **PlatformIO → Quick Access → Miscellaneous → PlatformIO Core CLI** at the project root.

```sh
pio run
pio run -t upload
pio device monitor
```

[Use Spindle day to day](USING_SPINDLE.md) · [Print the case](../enclosure/README.md) · [Test results](TESTING.md)
