# julgran-fw — firmware for the Julgran-PCB (Christmas tree board)

Firmware for a custom Christmas tree PCB with 101 addressable LEDs and an ESP32-C3. 25 assembled boards (JLCPCB) are being given to family and colleagues for Christmas 2026. The owner is Stefan (automation technician, licensed electrician). He reads Swedish and English; the docs in `docs/` are in Swedish.

## Read these first
- `docs/firmware-plan.md` — **the plan to implement.** Architecture, WiFi states, button behaviour, OTA via GitHub Pages, rollback, release process, priorities and test list.
- `docs/pixel-map.md` — LED index → chain, type (garland / big ball / solo ball / star) and star positions.
- `docs/layout-notes.md` — PCB/BOM facts and the actual parts JLC placed (the latest hardware truth).

The original hardware design notes live in Stefan's claude.ai project ("Christmas tree pcb", `design-notes.md`). They are partly outdated (95 LEDs, 470 µF caps, a 12 mA star part). **Where they disagree with this file or `layout-notes.md`, this file wins.**

## Hardware facts the code depends on
- **MCU:** ESP32-C3-MINI-1, 4 MB flash, native USB-Serial/JTAG on GPIO18/19 (USB-C). Flashing works over USB with no extra hardware.
- **LED outputs** (3.3 V → 74AHCT125 at 5 V → 510 Ω → SRV05-4 → chain). All are GRB, 800 kHz WS2812/SK6812 timing:

  | GPIO | Indices | Contents |
  |---|---|---|
  | 4 | 0–39 | LINE1 + LINE2, 40× 1515 "balls/garland" (TONYU DY-S1515065, 5 mA/ch) |
  | 5 | 40–69 | LINE3 (40–68) + MAINSTAR top star (69, WS2812B 5050) |
  | 7 | 70–99 | 6 stars × 5 px (SK6805-EC3210R, 5 mA/ch), star n = 70+5(n−1)…+4 |
  | 6 | 100 | STATUS-LED (use it for setup/OTA/error feedback) |

  One shared array: `CRGB leds[101]`, with offsets per `FastLED.addLeds`.
- **Buttons (back side):** BOOT = GPIO9 to GND, 10 kΩ pull-up (R11), active low. It's a strapping pin only at reset, so it's a normal input at runtime. RESET = EN.
- **Strapping pins with pull-ups:** GPIO2 (R12) and GPIO8 (R10). Never drive them low at boot.
- **Power:** USB-C 5 V only (5.1 kΩ CC pull-downs, so up to 3 A from the host), 3 A PTC. Practical LED budget about 2–2.5 A → always `FastLED.setMaxPowerInVoltsAndMilliamps(5, 2000)`.
- **Only 2 RMT TX channels on the C3 but 4 outputs.** FastLED 3.10's RMT5 driver shares them; all 4 chains work. Flicker while WiFi is active is **not yet confirmed either way**: ask Stefan.
- **Verified on the first real board (2026-12-17)** with `hwtest`: ESP32-C3 rev v0.4, 4 MB flash; all 4 chains full length (40/30/30/1); colour order **GRB** on all three LED types; pixel-map groups and chain order match the silkscreen; BOOT/RESET work. Rollback is enabled in the core's bootloader (`CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=1` in the C3 sdkconfig); the crashing-build test is still to do.
- **The LEDs are very bright.** 32/255 already drowns the silkscreen art. Master brightness levels are 8/16/32/64 (double-click), default 16. FastLED's power model assumes ~42 mA per white pixel; these parts draw ~15 mA, so the 2000 mA limit is conservative.

## Toolchain
- **pioarduino** platform `55.03.313` (Arduino-ESP32 core 3.3.13, ESP-IDF 5.5), pinned in `platformio.ini`. PlatformIO's own espressif32 platform only has core 2.x; core 4.x was judged too new.
- Libraries: FastLED 3.10.10, tzapu/WiFiManager 2.0.17, improv/Improv 1.2.7 (official SDK, framing only; the WiFi side is ours in `src/net.cpp`). Still to add: WebServer UI, `esp_https_ota`.
- **Separate PlatformIO core:** `[platformio] core_dir = ~/.platformio-julgran` with its own venv. Stefan's shared `~/.platformio` (other projects, ESP8266) must stay untouched: pioarduino installs its own fork of PlatformIO core into whatever penv runs it, and that broke the shared one once.
  - Run pio as `~/.platformio-julgran/penv/Scripts/pio.exe` (Windows).
  - Run builds from **PowerShell, not Git Bash**: ESP-IDF's tool installer refuses MSys/Mingw. Unset `MSYSTEM` if it is set.
- Envs: `julgran` (the firmware) and `hwtest` (`hwtest/main.cpp`, hardware test for a new board: chain walk, colours, groups, step, soak; serial keys 1–5, n, space, +/-, . ,).
- Board: `esp32-c3-devkitm-1`. Serial over native USB: `-DARDUINO_USB_MODE=1 -DARDUINO_USB_CDC_ON_BOOT=1`. The board shows up as COM3 (VID 303A).
- **Custom `partitions.csv`** (2 × 1920 KB OTA slots + nvs + otadata + coredump). It cannot be changed later via OTA. Firmware with WiFi is ~1.2 MB (63 %).
- Build number: `-DFW_BUILD=<int>` / `-DFW_VERSION="x.y.z"` via `PLATFORMIO_BUILD_FLAGS` from CI; local builds are `0` / `"dev"`. OTA compares the integer.
- Swedish portal texts: `include/wm_strings_sv.h` via `-DWM_STRINGS_FILE` (+ `-Iinclude`, because libraries don't see `include/` otherwise).

## Gotchas found so far
- If the board was plugged in with BOOT held, it stays in ROM download mode after flashing (no serial output) until RESET is pressed.
- Boot log lines are lost: the USB port re-enumerates on reset and `Serial.setTxTimeoutMs(0)` drops output while no host is listening. Probe the running firmware instead, e.g. with an Improv request (GET_CURRENT_STATE returns the IP).
- Open the serial port with DTR and RTS **released** (pyserial `dtr=False, rts=False` before `open()`), or the C3 can be held in reset.
- FastLED 3.10 keeps lib8tion helpers in namespace `fl` (e.g. `fl::dim8_video`).
- WiFiManager blocks with `delay()` while connecting and closing the AP. That is why all networking runs in its own FreeRTOS task (`net.cpp`), and `loop()` yields 1 ms per pass.
- WiFiManager always registers `/update`, `/u` and `/erase`; `net.cpp` blocks them on the open AP by registering 403 handlers first (`setWebServerCallback`).

## Status (2026-12-17)
v1.0 priorities from `docs/firmware-plan.md`:
1. ✅ LED effects (5), power limit, button: click = next effect, double-click = brightness, 3 s = setup AP, 10 s = factory reset with bottom-up hold feedback. NVS settings. Rollback confirmation after 60 s (`health.cpp`). Tested on the board.
2. ✅ WiFi: background connect (20 s, retry every 5 min); no WiFi saved → setup AP `Julgran-XXXX` for 5 min after power-on; 3 s → 10 min; AP closes 60 s after a successful save; Swedish captive portal; Improv over USB; mDNS `julgran-xxxx.local`; status LED: green 3 s on connect, blue pulse while the AP is open, red blink on reset. Phone setup and reconnect after reboot tested on the board.
   - Not yet tested: Improv scan/connect from an ESP Web Tools page, factory reset erasing WiFi, wrong password → OFFLINE, LED flicker with WiFi active.
3. ⏳ OTA pull from GitHub Pages + `bad_builds` + release workflow (GitHub Action on tag).
4. ⏳ ESP Web Tools page on GitHub Pages (USB recovery and Improv).
5. ⏳ Web UI in STA mode (effect, brightness slider, version/build, "check for update", auto-update on/off, manual `.bin` upload only for 5 min after a button press).

Repo: github.com/Sanji-Baby/julgran-fw (public). Commit identity is set per repo to the GitHub noreply address; never commit with Stefan's work email.

## Working rules
- The tree must work fully with **no WiFi ever configured**. LEDs start immediately at boot, and networking runs in the background and never blocks animation.
- Keep `loop()` non-blocking (no `delay()` in the main path). Use millis-based state machines.
- Every change that touches OTA, rollback, partitions or WiFi provisioning is checked against the test list in `docs/firmware-plan.md`.
- Deadline: boards must be flashed and gifted before Christmas (24 Dec 2026). Prioritise v1.0 must-haves from the plan. Everything else ships later via OTA.
