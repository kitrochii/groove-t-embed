<h1 align="center">GROOVE</h1>
<p align="center"><strong>A USB and Bluetooth media dial for the LILYGO T-Embed CC1101</strong></p>
<p align="center">
  <a href="https://github.com/kitrochii/groove-t-embed/tags"><img alt="Latest version" src="https://img.shields.io/github/v/tag/kitrochii/groove-t-embed?sort=semver&amp;style=flat-square&amp;color=daf972"></a>
  <img alt="ESP32-S3" src="https://img.shields.io/badge/ESP32--S3-T--Embed%20CC1101-2e3735?style=flat-square">
  <img alt="USB HID and Bluetooth LE" src="https://img.shields.io/badge/HID-USB%20%2F%20Bluetooth%20LE-2e3735?style=flat-square">
</p>
<p align="center">
  <a href="https://raw.githubusercontent.com/kitrochii/groove-t-embed/main/firmware/Groove-T-Embed-CC1101.bin"><strong>Download firmware (.bin)</strong></a> ·
  <a href="#install-with-launcher">Install</a> ·
  <a href="#controls">Controls</a> ·
  <a href="#build-from-source">Build</a>
</p>

Double-click the dial to switch between **Tracks** and **Volume**, then turn it to skip tracks or adjust your PC's volume. A single tap plays or pauses in either mode. The display shows the active mode, connection, battery charge, and last command sent. Groove uses standard HID media controls, so there's no companion app to install.

## Screens

| Tracks · Next track | Volume · Volume up |
| :---: | :---: |
| <img src="docs/screenshots/usb.png" width="320" alt="Groove over USB with Next track highlighted"> | <img src="docs/screenshots/volume.png" width="320" alt="Volume up with the Louder control highlighted"> |
| **Bluetooth · Play / Pause** | **Settings · Accent color** |
| <img src="docs/screenshots/bluetooth.png" width="320" alt="Groove over Bluetooth with Play / Pause highlighted in amber"> | <img src="docs/screenshots/settings.png" width="320" alt="Groove settings with the Lilac accent selected"> |

Screens rendered from the firmware UI. [Original mockup](preview.svg).

## Install with Launcher

1. Download [`Groove-T-Embed-CC1101.bin`](https://raw.githubusercontent.com/kitrochii/groove-t-embed/main/firmware/Groove-T-Embed-CC1101.bin) and copy it to a microSD card.
2. Open **Launcher → SD**, select the file, then choose **Install**. Launcher installs Groove into an application slot.
3. Use a **USB-C data cable** or pair **Groove Media Dial** in your PC's Bluetooth settings. **Auto** prefers USB and falls back to Bluetooth LE.

**Supported hardware:** LILYGO **T-Embed CC1101** with ESP32-S3 and a 320 × 170 ST7789 display. The original T-Embed without CC1101 has a different pinout.

## Controls

| Gesture | Action |
|---|---|
| Turn the dial right / left in **Tracks** | Next / previous track |
| Turn the dial right / left in **Volume** | Volume up / down |
| Tap the dial | Play / pause |
| Double-click the dial | Switch between **Tracks** and **Volume** |
| Tap the Back lever | Open settings |
| Hold Back for 1.5 seconds, then release | Deep sleep |

Groove starts in **Tracks**. After a single tap, it waits briefly for a second tap before sending Play / Pause, so switching modes leaves playback alone.

**Settings:** Turn the dial to select an item, press to edit, and press again to save. Back cancels the edit or closes the menu. Choose a connection mode, brightness, accent (**Lime / Lilac / Amber**), or dial direction. In **Bluetooth** mode, you can leave USB connected for power while sending commands over Bluetooth.

**Waking up:** Press Back again. If Launcher is configured to run after deep sleep, press the dial on its startup screen to open the menu. A standalone installation wakes straight into Groove. [Preview of the sleep prompt](docs/screenshots/sleep.png).

The screen confirms which command was sent. Standard HID media controls don't return the track title, playback state, or actual PC volume level.

## Build from source

Run this from the repository root with [PlatformIO](https://platformio.org/install/cli) installed:

```sh
pio run
```

The application image is `.pio/build/t-embed-cc1101/firmware.bin`. You can install it with Launcher.

<details>
<summary>Install without Launcher</summary>

Enter ESP32-S3 bootloader mode: hold the dial button while plugging in USB or resetting the board, then release it once the port appears. Run `pio run -t upload`. This writes the partition table and replaces any installed Launcher.

</details>
