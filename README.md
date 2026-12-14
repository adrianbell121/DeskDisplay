# DeskDisplay

Custom ESP-IDF 5.5.2 / LVGL 9.3 firmware for a Waveshare ESP32-S3-RGB-Matrix
(32 MB flash, 16 MB PSRAM) driving one 64 x 64 HUB75 panel.

The clock faces share the RTC-backed time. The original cyan ribbon clock keeps
its layout and animation. The new island face uses a small mixed-case date,
rounded clock digits with inline AM/PM, two lush coconut palms, a gently bobbing
white-sailed boat, and tiny birds that leave and return every 20–30 seconds.
Five more live animated faces add Neon Flock (boids), Lava Lounge, Warp Drive,
Jellyfish Disco, and Firework Party. Colors and motion are adjustable in
`boids-config.json` and `fun-faces-config.json`; see the
[playful faces guide](docs/playful-faces.md).

![Island face](docs/images/island.png)

## Build and use

For internet time, fill in the ignored root file `wifi.local.json` using
`wifi.example.json` as a template. After flashing, run
`.\.tools\host-python\Scripts\python.exe scripts/device.py --port COM4 wifi wifi.local.json`.
The board syncs on connection and hourly, displaying New York time with automatic
EST/EDT changes. See the [Wi-Fi setup guide](docs/firmware.md#wi-fi-credentials-and-hourly-internet-time).

To explore designs on your computer before building firmware, open
[`preview/index.html`](preview/index.html), or run `.\scripts\preview.ps1` and
visit <http://127.0.0.1:8765>. Widget Studio offers editable 64×64 layouts,
a library of faces/widgets/animations, keyframe and pixel animation tools, custom
date formats, and sample weather/calendar data bindings. See the
[Studio guide](preview/README.md) for usage and the current deployment limits.

Open this repository root in VS Code. On a fresh checkout, install Git and Python
3.11, then run these commands from the repository root:

```powershell
.\scripts\setup.ps1
.\scripts\idf.ps1 build
.\scripts\idf.ps1 -p COM4 flash
.\.tools\host-python\Scripts\python.exe scripts/device.py sync
```

The local tools are already installed in this workspace. Use `Ctrl+Shift+B` to
build, or **Terminal > Run Task** for flashing, monitoring, clock sync, and the
speaker test. Close the serial monitor before another task uses the USB port.

- In the board's Wi-Fi dashboard, use **BOOT button menu** to add or update the
  face you are editing, remove entries, or drag them into order. Removing an entry
  keeps its editable design in the library. **Show** displays a saved entry.
  Editor previews are temporary until you choose **Add** or **Update** in this menu.
- Tap **BOOT** to cycle through that saved menu. Its initial order is your saved
  Island face, cellular automata, Diagnostics, and Reverse Life clock.
  Diagnostics shows the Wi-Fi IP (or OFFLINE), uptime, saved weather location ZIP,
  and live HH:MM:SS AM/PM. An unavailable ZIP displays -----; leading zeros are kept.
  Without a saved scene, the built-in Island face is used. The game advances every
  250 ms. The time and its border form together in reverse, hold five seconds, then
  merge into the continuously running game using the same cell gradient. The completed overlay has a
  two-pixel blank inner gap, a one-pixel colored outline with 45° corners, and a
  one-pixel blank outer gap. In the board dashboard, open **Animation settings →
  Cellular automata / Reverse Life clock → Clock overlay border** to adjust the
  gaps, width, and chamfer or paint individual pixels. Use **Save to board**
  to keep the design across restarts. The grid clears every quarter
  hour. Old cells fade after 30 seconds and expire at 150 seconds. Timing and colors
  are in `cellular-automata-config.json` (rebuild/flash after editing).
  `switch_engine_spawn_seconds` adds a randomly placed and oriented switch engine
  every 15 seconds in this original game; set it to 0 to disable spawning.
- Hold **BOOT** for one second to play the speaker test.
- **Reverse Life clock** holds the time for the configured five seconds, clears,
  then plays the next clock's Life history backward until it forms on the next
  minute. It uses the shared update speed and colors. See the [face menu guide](docs/face-menu.md).
- Press **RST** to restart on the first saved menu face at 25% brightness.

## Project layout

```text
main/
  main.c              Startup, USB commands, and button handling
  board/              Display, audio, RTC, and board pin definitions
  ui/                 LVGL screens and animations
scripts/              Toolchain setup, builds, and USB controls
docs/
  firmware.md         Configuration, controls, and development notes
  hardware/           Board schematic and mechanical dimensions
  images/             Captures of the custom display modes
.vscode/              Shared build tasks and editor settings
CMakeLists.txt        ESP-IDF project entry point
sdkconfig.defaults   Board and library configuration
partitions.csv       Flash partition layout
dependencies.lock    Resolved component versions
```

ESP-IDF expects `main/` and the project configuration at the repository root.
Downloaded tools (`.tools/`), build output (`build/`), managed components, and
runtime configuration stay local and are hidden in the VS Code Explorer.

See the [firmware guide](docs/firmware.md) for USB commands, clock setup, speaker
volume, hardware references, and extension points.

Select a face through USB:

```powershell
.\.tools\host-python\Scripts\python.exe scripts/device.py mode island
.\.tools\host-python\Scripts\python.exe scripts/device.py mode clock
```

## Upstream references

Board wiring and hardware documentation originate from
[Waveshare's ESP32-S3-RGB-Matrix repository](https://github.com/waveshareteam/ESP32-S3-RGB-Matrix).
The project retains the upstream [Apache 2.0 license](LICENSE).
Managed components retain their respective licenses.
