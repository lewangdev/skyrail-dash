# Skyrail Dash

[中文说明](README.md)

<img align="right" width="240" src="assets/skyrail-dash-en.gif" alt="Simulated gameplay showing a ginger cat jumping over hurdles and sliding under gates.">

Race across floating bridges at sunset with a ginger cat in a red scarf. Follow the coins, dodge the stone guardians and see how far you can go. Skyrail Dash runs offline on the FoloToy AI Passport.

## Play

1. Press **OK** to start. In **Tilt** mode, hold the device in your usual playing position. Wait for the green check mark and the end of the countdown.
2. Tilt left or right to move to an outside lane. Return to your starting angle to move back to the middle. Change lanes early to avoid statues.
3. Press **Up** to jump over red hurdles and **Down** to slide under teal gates.
4. Collect 12 coins to earn a shield that absorbs one hit. Press **OK** after a fall to try again. Your best distance is saved.

<br clear="right">

Tap **Up** or **Down** on the title, pause or results screen to switch modes when the motion sensor is available. If you change your grip, pause and press **OK** to resume. The game calibrates again before the countdown ends.

| Mode | Steer | Jump or slide | Pause |
| --- | --- | --- | --- |
| Tilt | Tilt left or right | Up to jump, Down to slide | Press OK |
| Buttons | Up for left, Down for right | Tap OK as you approach a hurdle or gate. The game chooses the move for your lane. | Hold OK |

If calibration times out or motion readings stop during a run, the game pauses and switches to Buttons. Press **OK** to continue.

## Settings

On the title, pause or results screen, **hold Down** for half a second. Tap OK to cycle through the options. Use Up and Down to adjust the selected value. **Hold OK** to save and return. The game remembers your choices after a restart.

- Brightness changes immediately, from 10% to 100% (default 80%).
- Volume ranges from 0% to 100% (default 70%). Listen for a sample sound as you adjust it. Choose 0% to mute.
- Set the display to turn off after 15 or 30 seconds, 1, 2 or 5 minutes of inactivity, or choose Never. The default is 1 minute. The screen stays on during the countdown and while running.

Press Up, Down or OK once to wake the screen. This first press has no other effect. If saving fails, hold OK again to retry. A second failure returns you to the game with your changes in effect for this session only.

Run `./tools/preview_settings.sh` with a C compiler and FFmpeg to render previews in `build/settings/`.

## Sound

Each trail of coins plays a rising four-note tune. Listen for the shield, the rush of a slide and the sound of a new record. Hold **Up** on the title, pause or results screen to toggle sound. A red cross on the speaker means the game is muted. Restarting restores the volume last saved in Settings.

## Test and preview

Use Bash, Python 3.9 or newer and a C11 compiler on macOS or Linux. The preview also needs AddressSanitizer, UndefinedBehaviorSanitizer and FFmpeg with libx264.

```sh
SKYRAIL_LANG=en ./tools/validate.sh --static
SKYRAIL_LANG=en ./tools/preview_dash.sh
```

The preview runs scripted inputs through the game and renderer. It checks 7,000 frames against full-screen rendering and writes a video with sound, a GIF, a contact sheet and a separate audio sample to `build/en/`. The simulation runs at 40 frames per second. The device reports its own frame rate over serial after 10 seconds of running.

## Build the firmware

The target is an ESP32-C3 with 8 MB of flash. Activate ESP-IDF 5.5.3 or point `AI_PASSPORT_IDF_ROOT` at your installation. The build script also checks `$HOME/esp/esp-idf-v5.5.3`.

```sh
SKYRAIL_LANG=en ./tools/build_dash.sh
```

The script tests the code, builds the English UI and device logs, then checks the partition layout and merged image. The full image is `build/en/FoloToy-AI-Passport-full.bin`. Debug symbols and the manifest are in `build/en/firmware/<sha256>/`. Omit `SKYRAIL_LANG=en` for the Chinese build under `build/`.

**Flashing the full image replaces the installed game and may reset settings or records.** Back up anything you need first. In an ESP-IDF shell, identify the device and replace `PORT` with its serial port.

```sh
python -m serial.tools.list_ports -v
python -m esptool --chip esp32c3 --port PORT --baud 460800 write_flash 0x0 build/en/FoloToy-AI-Passport-full.bin
```

## Inside the game

- [Game logic](main/game.c) updates in steps of at most 10 ms. [Steering](main/tilt.c) measures gravity and uses different thresholds to change lanes and return to the center.
- [The renderer](main/paint.c) draws directly to two 16-row RGB565 buffers, using 15 KiB for the display buffers. [Sound effects](main/sfx.c) use a four-voice synthesizer and a dedicated [playback task](main/speaker.c).
- Artwork is included. To regenerate [English labels](main/sky_labels_en.inc), install Pillow, set `DASH_FONT_DIR` to the directory containing SourceHanSansCN-Heavy.otf and SourceHanSansCN-Medium.otf, then run `python3 -B tools/sky_art.py --en`. Run the generator without `--en` for the shared sprites and Chinese labels.

## Credits

Based on the [FoloToy AI Passport](https://github.com/FoloToy/ai-passport) board support package and display and motion code from [Pelican Bike Challenge](https://github.com/FoloToy/pelican-bike-challenge) and [Windbell Village](https://github.com/lewangdev/windbell-village). See the [MIT license](LICENSE).
