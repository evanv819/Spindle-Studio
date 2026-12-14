# Spindle gallery

[Project](../README.md) · [Setup](GETTING_STARTED.md) · [Controls and settings](USING_SPINDLE.md) · [Print guide](../enclosure/README.md)

The round views were rendered at 412 × 412 by the [Mac test harness](../tests/host.cpp) using the same LVGL screens as the board. The sunset label comes from the [sample artwork generator](../src/media/sample.h). The song, weather, battery, network address and pairing code are test data.

## Three home layouts

| Vinyl | Sleeve | Focus |
| :---: | :---: | :---: |
| ![Spinning vinyl label](vinyl.png) | ![Upright cover](sleeve.png) | ![Elapsed time display](focus.png) |

## From pairing to playback

| Pairing | Waiting for cover art | Evergreen |
| :---: | :---: | :---: |
| ![Pairing prompt](pair.png) | ![Plain record label](plain.png) | ![Evergreen record with artwork](record.png) |

| Mid-swipe | Playing | Paused |
| :---: | :---: | :---: |
| ![Record and controls during a drag](swipe.png) | ![Playback in Evergreen](controls.png) | ![Paused player](paused.png) |

## Personalization

| Album color | Fixed color | Voice enabled |
| :---: | :---: | :---: |
| ![Album color settings](studio.png) | ![Evergreen settings](customize.png) | ![Iris with voice enabled](custom-iris.png) |

| Matching playback controls | Alternate theme | Listening |
| :---: | :---: | :---: |
| ![Controls tinted to match the cover](nowplaying.png) | ![Home with another palette](theme.png) | ![Voice prompt](listening.png) |

## At the desk

| Connect Studio | Idle clock |
| :---: | :---: |
| ![Sample Studio address and pairing code](connect.png) | ![Time, date, temperature, weather and battery status](clock.png) |

## Web dashboard

These are Chromium captures of the [offline preview](../web/index.html). Open the downloaded HTML file from Finder to try it. On the board, the dashboard uses live status and an image thumbnail.

![Desktop Studio dashboard](studio-web.png)

<details>
<summary>Compare phone and narrow layouts</summary>

| 390 px wide | 320 px wide |
| :---: | :---: |
| ![Mobile dashboard](studio-phone.png) | ![Narrow phone dashboard](narrow.png) |

</details>

## Inside the Orb

These are CAD renders. In the rightmost view the two orange keys slide outward over the cradle, leaving the rear shell clear.

| On the stand | Tray installed | Cradle and keys |
| :---: | :---: | :---: |
| ![Orb with simulated display](../enclosure/views/assembled.png) | ![Blue tray viewed from behind](../enclosure/views/tray.png) | ![Battery cradle retained by two keys](../enclosure/views/locks.png) |

[Print the fit ring](../enclosure/STL/ring.stl) · [Read the assembly guide](../enclosure/README.md) · [Review measured and estimated dimensions](../enclosure/Clearances.md)
