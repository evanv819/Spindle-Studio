# Using Spindle

[First upload](GETTING_STARTED.md) · [Gallery](GALLERY.md) · [Case assembly](../enclosure/README.md)

## Find your way around

Swipe left to move forward and right to go back. The pages follow your finger. Release to settle on a page.

| Home | Playback | Customize | Spindle Studio |
| :---: | :---: | :---: | :---: |
| ![Vinyl layout](vinyl.png) | ![Transport buttons](nowplaying.png) | ![Layout and voice controls](studio.png) | ![Example pairing page](connect.png) |
| Album and progress | One swipe left | Two swipes left | Three swipes left |

The address and code in the preview are fictional. Read the current values from your own board.

## Control playback

1. Start music on your iPhone. The record accelerates to its saved speed. The outer ring tracks the song position.
2. Swipe left once. Tap the left or right button to go back or forward. Tap the center to pause or resume. Dragging away from a control cancels the tap.
3. Swipe right to return home. The label coasts to a stop on pause. If a command is ignored, check whether the iPhone Lock Screen offers that action for your current app.

## Choose a look

1. Swipe left twice from home to open **Customize**.
2. Pick **Vinyl** for the animated record, **Sleeve** for upright artwork or **Focus** for elapsed time.
3. Choose **Album color** to sample each cover. The last palette remains during a lookup. A grayscale cover gives a silver accent. To lock a color, tap Evergreen, Apricot, Sea glass, Iris or Rose.
4. Wait two seconds for settings to save. Swipe right twice to return home. A one-second hold on the record also cycles the themes. Holding the pause button will never switch colors.

## Connect the dashboard

1. Connect the board to Wi-Fi using the [setup guide](GETTING_STARTED.md#configure-wi-fi). Put your phone or Mac on the same trusted home network.
2. Swipe left three times from home. Enter `http://spindle.local/` in your browser. If that fails, type `http://` followed by the IP address on the display.
3. Enter the six-digit code **on your device**. Each restart generates a fresh code. Six failed attempts trigger a 30-second cooldown.
4. Try another layout or adjust brightness and record speed. **Reset** discards unsaved edits. **Save changes** sends them to the board. Look for **Applied** and wait two seconds before turning off the device.
5. Choose **Disconnect** on a shared computer. This removes the pairing code from that browser tab.

[![Studio desktop view with sample music and settings](studio-web.png)](studio-phone.png)

Studio uses local, unencrypted HTTP. The code limits casual access to the settings and song data. Keep it on a trusted LAN and keep the port closed to the internet. You can inspect the [page source](../web/index.html) or open that file directly from Finder to try sample settings in a browser window.

## Set the clock and weather

1. Under **Desk clock**, select the idle delay, time zone, 12- or 24-hour format and temperature unit. Defaults are one minute, Eastern US, 12 hours and Fahrenheit.
2. For optional weather, choose **Choose city**, type a city, select a result and press **Save changes**. Use **Turn off weather** and save to remove the city.
3. Wait for the board to obtain network time, pause playback and leave the screen alone for the chosen delay. Tap once to wake it without sending a playback command. Resuming playback also wakes it.

The browser sends the location search to [Open-Meteo geocoding](https://open-meteo.com/en/docs/geocoding-api). When enabled, the board requests [current conditions](https://open-meteo.com/en/docs) for coordinates rounded to two decimals. It refreshes about every 30 minutes between cover requests and hides data older than 90 minutes.

## Read the battery indicator

The home screen, clock and connection page show a voltage-based estimate. The fourth page also shows volts. Spindle filters nine readings every five seconds and hides implausible values. USB power and changing load can skew the percentage. A reading by itself cannot confirm charging or even that a cell is connected.

## Try optional voice control

1. Open **Customize** on the touchscreen and tap **Voice**. Wait for the switch to turn on. Only the local screen has this switch.
2. Say **“Hi ESP”** slowly. Wait until **Listening…** appears, then speak one command. Repeat the wake phrase for each command.
3. To stop listening, tap **Voice** again. The microphone starts off on every boot. Recognition runs locally and the firmware does not store or transmit audio.

| Action | Phrases |
| --- | --- |
| Play or pause | “Play music”, “Pause music”, “Pause playback” |
| Skip | “Next song”, “Previous song” |
| Appearance | “Change theme” |
| Backlight | “Turn on the backlight”, “Turn off the backlight”, “Backlight is brightest”, “Backlight is darkest” |

Tap a dark screen to restore brightness. The wake phrase follows the [Waveshare English example](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.46/Arduino). If initialization fails, check the `[voice]` messages in Monitor.

## Where covers come from

Apple Media Service sends text and playback data. When an album is missing from the cache, Spindle sends artist and album to iTunes Search, with Deezer as a fallback. During an iTunes cooldown it can try Deezer first. A missing or unmatched album can trigger a search by artist and title. Catalog results sometimes show another edition. No streaming account credentials are needed.

The eight-cover cache lives in PSRAM and clears on restart. A cold connection, time sync and a failed first search can all delay new art. The `[art]` log measures time from metadata to the first prepared frame. See [troubleshooting](GETTING_STARTED.md#troubleshooting) and the [Apple Search API page](https://performance-partners.apple.com/search-api) for more context.
