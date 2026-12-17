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
- **Only 2 RMT TX channels on the C3 but 4 outputs.** Verify that all 4 chains work and that nothing flickers while WiFi is active.
- **Verify on the first real board:** star part and colour order (GRB), chain lengths, button polarity, and that rollback is active in the bootloader.

## Toolchain
- PlatformIO + Arduino-ESP32 core 3.x + FastLED. Libraries: WiFiManager (tzapu), Improv WiFi, WebServer, ESPmDNS, `esp_https_ota`.
- Board: `esp32-c3-devkitm-1`. Serial over native USB needs `-DARDUINO_USB_MODE=1 -DARDUINO_USB_CDC_ON_BOOT=1`.
- **Custom `partitions.csv`** from the firmware plan (2× ~1.9 MB OTA slots + nvs + otadata + coredump). It cannot be changed later via OTA, so it must be right before the 25 boards are flashed.
- Commands: `pio run` · `pio run -t upload` · `pio device monitor -b 115200`.
- Build number comes from a build flag (`-DFW_BUILD=<int>`) set by CI from the git tag. OTA compares this integer.

## Missing files to add
- `include/pixel_map.h` (plus `pixelkarta.csv` / `pixelkarta.png`) were generated in a claude.ai chat on 2026-12-14. Stefan copies them in from there. Don't regenerate them; they were traced from the production Gerbers.

## Working rules
- The tree must work fully with **no WiFi ever configured**. LEDs start immediately at boot, and networking runs in the background and never blocks animation.
- Keep `loop()` non-blocking (no `delay()` in the main path). Use millis-based state machines.
- Every change that touches OTA, rollback, partitions or WiFi provisioning is checked against the test list in `docs/firmware-plan.md`.
- Deadline: boards must be flashed and gifted before Christmas (24 Dec 2026). Prioritise v1.0 must-haves from the plan. Everything else ships later via OTA.
