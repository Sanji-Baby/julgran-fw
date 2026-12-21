# patch_fastled.py — PlatformIO pre-build script (julgran env): one RMT channel, both memory blocks
#
# Why: the ESP32-C3 has 2 RMT TX channels with 48 words each. FastLED 3.10.10 shares them
# between our 4 LED outputs and, seeing "memory pressure", gives each channel only 1 block
# (48 words). The buffer is then refilled from an interrupt with roughly one pixel (~30 us)
# of margin. WiFi interrupts take 40-50 us and pre-empt it (FastLED's own
# README_RMT_WIFI_ROBUSTNESS.md), so the hardware re-sends stale words: a dark lamp next to a
# lit one flashes in a single colour for one frame (green, the first byte in GRB order),
# filmed on the tree 2026-12-21.
#
# The fix: a single TX channel with both blocks (96 words, twice the margin). FastLED already
# sends more strips than it has channels one after another on a free channel, so the 4 chains
# go out in turn on that one channel. Two edits, both behind -DJULGRAN_RMT_ONE_CHANNEL:
#   1. rmt_memory_manager: no memory-pressure halving (the channel gets 2 blocks).
#   2. channel_driver_rmt: never create a second channel; a strip waits for the one in use.
#
# The edits are applied to the copy in .pio/libdeps (CI installs a fresh one each build).
# If FastLED's text does not match (another version), the build stops: the fix must never
# silently disappear.
import os

Import("env")  # noqa: F821  (provided by PlatformIO/SCons)

MARK = "JULGRAN_RMT_ONE_CHANNEL"

PATCHES = [
    (
        "src/platforms/esp/32/drivers/rmt/rmt_5/rmt_memory_manager.cpp.hpp",
        "    bool memory_pressure =\n"
        "        (requested_blocks > 1 &&\n"
        "         channels_at_requested_rate < kMemoryPressureThreshold);\n",
        "    bool memory_pressure =\n"
        "        (requested_blocks > 1 &&\n"
        "         channels_at_requested_rate < kMemoryPressureThreshold);\n"
        "#ifdef JULGRAN_RMT_ONE_CHANNEL\n"
        "    memory_pressure = false;  // julgran: the one TX channel gets both memory blocks\n"
        "#endif\n",
    ),
    (
        "src/platforms/esp/32/drivers/rmt/rmt_5/channel_driver_rmt.cpp.hpp",
        "    // Strategy 3: Create new channel if HW available\n",
        "#ifdef JULGRAN_RMT_ONE_CHANNEL\n"
        "    // julgran: never a second channel; the strip waits for the one in use (poll()).\n"
        "    for (auto &ch : mChannels) {\n"
        "        if (ch.channel) {\n"
        "            return nullptr;\n"
        "        }\n"
        "    }\n"
        "#endif\n"
        "    // Strategy 3: Create new channel if HW available\n",
    ),
]


def patch():
    root = os.path.join(env.subst("$PROJECT_LIBDEPS_DIR"), env.subst("$PIOENV"), "FastLED")  # noqa: F821
    for rel, old, new in PATCHES:
        path = os.path.join(root, rel)
        if not os.path.isfile(path):
            raise SystemExit(f"patch_fastled: {path} not found (FastLED not installed or another version)")
        with open(path, encoding="utf-8", newline="") as f:
            text = f.read()
        if MARK in text:
            continue  # already patched
        crlf = "\r\n" in text
        if crlf:
            text = text.replace("\r\n", "\n")
        if text.count(old) != 1:
            raise SystemExit(f"patch_fastled: the expected code is not in {rel}: FastLED changed, check the fix")
        text = text.replace(old, new)
        if crlf:
            text = text.replace("\n", "\r\n")
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write(text)
        print(f"patch_fastled: patched {rel}")


patch()
