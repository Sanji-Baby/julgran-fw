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
- **Only 2 RMT TX channels on the C3 but 4 outputs.** Since 1.1.2 FastLED is patched (`scripts/patch_fastled.py`, `-DJULGRAN_RMT_ONE_CHANNEL`) to use **one** TX channel with both memory blocks (96 words) and send the 4 chains in turn: see "WiFi glitches" below. `show()` then takes up to ~12 ms of the 16 ms frame; still 62 fps.
- **Verified on the first real board (2026-12-17)** with `hwtest`: ESP32-C3 rev v0.4, 4 MB flash; all 4 chains full length (40/30/30/1); colour order **GRB** on all three LED types; pixel-map groups and chain order match the silkscreen; BOOT/RESET work. Rollback is enabled in the core's bootloader (`CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=1` in the C3 sdkconfig); the crashing-build test is still to do.
- **The LEDs are very bright.** 32/255 already drowns the silkscreen art. Master brightness levels are 8/16/32/64 (double-click), default 16. FastLED's power model assumes ~42 mA per white pixel; these parts draw ~15 mA, so the 2000 mA limit is conservative.

## Toolchain
- **pioarduino** platform `55.03.313` (Arduino-ESP32 core 3.3.13, ESP-IDF 5.5), pinned in `platformio.ini`. PlatformIO's own espressif32 platform only has core 2.x; core 4.x was judged too new.
- Libraries: FastLED 3.10.10, tzapu/WiFiManager 2.0.17, improv/Improv 1.2.7 (official SDK, framing only; the WiFi side is ours in `src/net.cpp`). ESP-IDF `esp_https_ota` / `esp_http_client` / `esp_crt_bundle` straight from the core. Arduino `WebServer` for the web UI.
- Web UI page: `ui/index.html` (Swedish), gzipped into the generated `include/ui_page.h` by `scripts/embed_ui.py` (pre-build `extra_scripts`, julgran env only; the header is in `.gitignore`). Not the same as `web/`, which is the Web Tools site on Pages.
- `scripts/patch_fastled.py` (pre-build, julgran env) edits the pinned FastLED 3.10.10 in `.pio/libdeps` and stops the build if the code it expects is not there. Changing FastLED sources or flags recompiles all of FastLED (~10 min locally).
- **Separate PlatformIO core:** `[platformio] core_dir = ~/.platformio-julgran` with its own venv. Stefan's shared `~/.platformio` (other projects, ESP8266) must stay untouched: pioarduino installs its own fork of PlatformIO core into whatever penv runs it, and that broke the shared one once.
  - Run pio as `~/.platformio-julgran/penv/Scripts/pio.exe` (Windows).
  - Run builds from **PowerShell, not Git Bash**: ESP-IDF's tool installer refuses MSys/Mingw. Unset `MSYSTEM` if it is set.
- Envs: `julgran` (the firmware) and `hwtest` (`hwtest/main.cpp`, hardware test for a new board: chain walk, colours, groups, step, soak; serial keys 1–5, n, space, +/-, . ,).
- Board: `esp32-c3-devkitm-1`. Serial over native USB: `-DARDUINO_USB_MODE=1 -DARDUINO_USB_CDC_ON_BOOT=1`. The board shows up as COM3 or COM4 (VID 303A); another board, or the same one after a restart, can get a new number, so check `[System.IO.Ports.SerialPort]::GetPortNames()`. The USB serial number is the board's MAC, which tells boards apart (the first test tree was `julgran-d8e0`).
- **Custom `partitions.csv`** (2 × 1920 KB OTA slots + nvs + otadata + coredump). It cannot be changed later via OTA. Firmware with WiFi, TLS, OTA and the web UI is ~1.46 MB (74 %).
- Build number: `-DFW_BUILD=<int>` / `-DFW_VERSION="x.y.z"` via `PLATFORMIO_BUILD_FLAGS` from CI; local builds are `0` / `"dev"`. OTA compares the integer.
- Swedish portal texts: `include/wm_strings_sv.h` via `-DWM_STRINGS_FILE` (+ `-Iinclude`, because libraries don't see `include/` otherwise).

## Gotchas found so far
- If the board was plugged in with BOOT held, it stays in ROM download mode after flashing (no serial output) until RESET is pressed.
- Boot log lines are lost: the USB port re-enumerates on reset and `Serial.setTxTimeoutMs(0)` drops output while no host is listening. Probe the running firmware instead with the console: `info` (see below).
- Open the serial port with DTR and RTS **released** (pyserial `dtr=False, rts=False` before `open()`), or the C3 can be held in reset.
- To reset the C3 from a script: RTS=1 with DTR=0, then RTS=0. On Windows (usbser.sys) write DTR after each RTS change, or the new RTS state is never sent.
- PowerShell mangles double quotes in `python -c "..."`: put test scripts in a file.
- FastLED 3.10 keeps lib8tion helpers in namespace `fl` (e.g. `fl::dim8_video`).
- WiFiManager blocks with `delay()` while connecting and closing the AP. That is why all networking runs in its own FreeRTOS task (`net.cpp`), and `loop()` yields 1 ms per pass.
- WiFiManager always registers `/update`, `/u` and `/erase`; `net.cpp` blocks them on the open AP by registering 403 handlers first (`setWebServerCallback`).

## Status (2026-12-21)
1.1.2 (build 112, stable since 2026-12-21): "Slumpa" checkbox under "Tända lampor" (each garland line, the big balls and the solo balls rotate which lamps light every 3–6 s of effect time, 0.45 s squared fade; NVS key `shuffle`, API `shuffle=0|1`), the low-brightness colour fix and the one-channel RMT patch. The new test tree is `julgran-f820` (channel beta).

12 trees are flashed on 2026-12-18 with stable 1.1.1 (build 111) from the Web Tools page. One new tree got 1.0.4 before that (updates itself on WiFi). A tree that never gets WiFi keeps that image forever.

v1.0 priorities from `docs/firmware-plan.md`:
1. ✅ LED effects (6 since 1.1.0: Klassisk, Färgglad, Regnbåge, Glitter, Snöfall, Stilla; all run on an effect clock scaled by Settings speed 33–300 %, and twinkle/sparkle counts follow Settings density, 128 = the original look), power limit, button: click = next effect, double-click = brightness, 3 s = setup AP, 10 s = factory reset with bottom-up hold feedback. NVS settings. Rollback confirmation after 60 s (`health.cpp`). Tested on the board.
2. ✅ WiFi: background connect (20 s, retry every 5 min); no WiFi saved → setup AP `Julgran-XXXX` for 5 min after power-on; 3 s → 10 min; AP closes 60 s after a successful save; Swedish captive portal; Improv over USB; mDNS `julgran-xxxx.local`; status LED: green 3 s on connect, blue pulse while the AP is open, red blink on reset. Tested on the board: phone setup, reconnect after reboot, Improv connect from the Web Tools page, factory reset erases WiFi (settings back to default, `bad_builds` kept), wrong password → OFFLINE with the tree at a steady 62 fps.
   - Improv sends `http://<ip>/` as the device URL (ESP Web Tools' "Visit device"), the IP because Android does not always resolve `.local`.
3. ✅ OTA pull (`ota.cpp`, own task): check 60 s after online, then 22–26 h; 1 h after a failure; skipped while the setup AP is open or the running image is unconfirmed. `esp_https_ota` + cert bundle, ~16 s for 1.5 MB, green bottom-up fill at brightness ≤ 16. NVS namespace `ota` (survives factory reset): `bad`, `trying`, `retried`. Rollback rule: a build that rolls back after a PANIC/WDT/BROWNOUT/LOCKUP reset is banned at once; any other reset in its first minute (power cut, RESET, USB reset) gets one more try. Loop WDT on, so a hung `loop()` rolls back too. Tested on the board: dev → 100 → 102, crash before confirm → rollback + banned + skipped, reset at 50 % of a download → old build boots and retries, USB reset of a new build → one more try → installed.
   - During a download the tree drops to ~36 fps (longest gap ~77 ms: flash writes stall the single core). Normal running with WiFi: 62 fps, gaps ≤ 47 ms.
4. ✅ Release/promote workflows and the ESP Web Tools page (see "Releases"). Install tested 2026-12-17: Stefan flashed a blank new board with 1.0.4 (stable) from the page and it lit up. Not tested from another computer.
5. ✅ Web UI in STA mode (`web.cpp`, runs in the network task): effect buttons, brightness slider (8–255, squared mapping, `BRIGHTNESS_MIN`), version/build, "Sök efter uppdatering", auto-update on/off; `#avancerat` in the address shows channel, manual `.bin` upload and IP/signal. API: `GET /api/state`, `POST /api/set|check|update`; every POST needs header `X-Julgran: 1` (CSRF guard). It listens only while the setup AP is closed (WiFiManager needs port 80): `Web::stop()` before the portal opens, `Web::start()` after. mDNS advertises `_http._tcp`. Main reads effect/brightness from Settings every frame, so button and web share one truth.
   - Manual upload (`Ota::upload*` in `ota.cpp`, same lock as the pull OTA): unlocked 5 min after a short click or double-click; refused while the image is unconfirmed. Checks: first byte 0xE9 + `esp_app_desc_t` magic at offset 32 (rejects `-factory.bin`), the marker `#julgran-build:<n>#` that every image carries (rejects `hwtest` and foreign images, and gives the build for `trying`/`bad_builds`), then `esp_ota_end`'s SHA check. Tested on the board 2026-12-17: factory.bin, image without marker and a corrupted image all refused with Swedish messages; a good image (~17 s for 1.5 MB) → restart into the other slot → confirmed after 60 s, settings kept. 62 fps (gap 21 ms) while serving 80 requests. Not yet tested: web UI coming back after the setup AP closes; upload of a build > 0 that crashes (should be banned like an OTA build).
   - Below brightness ~8 the dim parts of the effects round to 0 channel by channel (Glitter base red out < 6, green in ≥ 10), hence the slider floor.

**Flicker (2026-12-17):** Stefan saw a faint flicker, mostly on the stars. The steady test picture (`still on`) was calm, so the RMT output is clean with WiFi active. The cause was slow fades: at master brightness 16 a channel has ~16 levels, and a slow fade steps visibly on the tiny star LEDs. Rule for effects: **no slow fades over a small range on the stars**; use steady light plus quick twinkles (`starTwinkle()` in `effects.cpp`). In 1.0.5 for Klassisk and Snöfall; Stefan has not yet confirmed it looks right. FastLED switches temporal dithering off by itself below 100 fps (we run at 62), so dithering is not the cause.
**WiFi glitches (2026-12-21, fixed mostly in 1.1.2):** with "Tända lampor" below 100 % a dark lamp next to a lit one flashed pure green for one frame (filmed: LED 27, nothing else changed). Cause: FastLED's RMT5 planner gave each of the 2 C3 channels only 48 words, so the refill interrupt had ~1 pixel (~30 µs) of margin, and WiFi interrupts (40–50 µs, higher priority, see FastLED's `README_RMT_WIFI_ROBUSTNESS.md`) made the hardware re-send stale words: the first byte of the next pixel, green in GRB. Invisible when all lamps have the same colour, which is why `still on` looked calm. With the one-channel patch (96 words) Stefan saw no green flashes; **rare white blips on garland/ball lamps remain** (a whole stale pixel). The real fix would be a DMA-driven output (no refill interrupt), after Christmas. 1.1.1 trees on WiFi still have the green flashes.
- Low brightness: FastLED's `scale8` rounds each channel down on its own, so dim mixed colours lose channels one by one (snow white passes (0,1,1), looks green). `Leds::hueSafe()` blacks out a pixel whose main channel would round to 0; the Slumpa fade cuts at output level 2 (`FADE_FLOOR`).
- Related: `CONFIG_RMT_TX_ISR_CACHE_SAFE` is off in the precompiled core, so the RMT ISR is blocked during flash writes (OTA download, NVS writes from another task). It could give a garbled frame. During OTA the tree shows the static green fill, so it would hardly show. A fix would be a mutex between `esp_https_ota_perform()` and `FastLED.show()`.

Still to test: Install from another computer, a real power pull mid-download (the USB reset test covers the same code path).

## Releases (GitHub Pages, branch `gh-pages`, https://sanji-baby.github.io/julgran-fw/)
- `git tag -a v1.0.5 -m "<notes, Swedish>" && git push origin v1.0.5` → `release.yml` builds with `FW_BUILD = X*100 + Y*10 + Z` (so Y and Z must be 0–9) and publishes `fw/julgran-<b>.bin`, `-factory.bin`, `.json`, `-webtools.json` and `beta/manifest.json` + `beta/webtools.json`. Takes ~4 min, then ~1 min for Pages.
- `gh workflow run promote.yml` (current beta) or `-f build=104` → `stable/`. Trees only install a build newer than their own, so promoting an older build only stops trees that have not updated yet.
- `site.yml` republishes `web/` (the Swedish Web Tools page, `#beta` for the beta channel) when it changes on main.
  - `web/index.html` = page, texts and the `NEWS` / `IDEAS` lists at the end (add a `NEWS` line per release; a version missing there still shows with the notes from its manifest). `web/gran.js` = the tree on a canvas: LED positions from `pixel_map.h`, effects ported from `effects.cpp`, button timing from `config.h`. A new or changed firmware effect must be copied there by hand. The board outline is hand-drawn. Fonts (OFL) are hosted in `web/fonts/`.
  - Pages is static and HTTPS, so the page cannot read from or control a tree on the home network (`http://`); it only links to `http://julgran-xxxx.local/`.
- Builds used so far: 100, 101 (banned on Stefan's board by the crash test, a normal build otherwise), 102, 103, 104, 105, 106 (web UI), 110 (1.1.0: speed/quantity, Stilla), 111 (1.1.1: coverage slider "Tända lampor"), 112 (1.1.2: Slumpa, low-brightness colour fix, one-channel RMT). **Stable = beta = 112** (promoted 2026-12-21; the 12 trees get it within a day if they have WiFi and auto-update).

## Serial console (USB, next to Improv; lowercase lines)
`info` (firmware, OTA state, bad_builds, WiFi, IP, web UI and upload lock, fps and longest frame gap since the last info), `ota` (check now), `channel beta|stable`, `auto on|off`, `still on|off` (steady warm-white test picture), `crash` (abort, for the rollback test). Stefan's first test tree (`julgran-d8e0`) is factory reset and given away (2026-12-18); a new test tree will be set up later and needs `channel beta` (console or #avancerat), since a fresh install always starts on stable.

Repo: github.com/Sanji-Baby/julgran-fw (public). Commit identity is set per repo to the GitHub noreply address; never commit with Stefan's work email.

## Working rules
- The tree must work fully with **no WiFi ever configured**. LEDs start immediately at boot, and networking runs in the background and never blocks animation.
- Keep `loop()` non-blocking (no `delay()` in the main path). Use millis-based state machines.
- Every change that touches OTA, rollback, partitions or WiFi provisioning is checked against the test list in `docs/firmware-plan.md`.
- Deadline: boards must be flashed and gifted before Christmas (24 Dec 2026). Prioritise v1.0 must-haves from the plan. Everything else ships later via OTA.
