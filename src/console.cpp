#include "console.h"

#include <Arduino.h>
#include <string.h>

#include "effects.h"
#include "leds.h"
#include "ota.h"
#include "settings.h"
#include "web.h"

namespace Console {

void line(const char* text, Print& out) {
  if (!strcmp(text, "info")) {
    Ota::printInfo(out);
    printNetInfo(out);
    Web::printInfo(out);
    out.printf("tree       effect %u (%s), brightness %u, uptime %lu s, free heap %u\n", Settings::effect(),
               Effects::name(Settings::effect()), Settings::brightness(), (unsigned long)(millis() / 1000),
               (unsigned)ESP.getFreeHeap());
    uint32_t fps, gap, showUs;
    Leds::takeStats(millis(), fps, gap, showUs);
    out.printf("tree       %lu fps, longest gap between frames %lu ms, longest show() %lu us (since the last info)\n",
               (unsigned long)fps, (unsigned long)gap, (unsigned long)showUs);
  } else if (!strcmp(text, "ota")) {
    Ota::requestCheck();
    out.println("ok: checking for an update");
  } else if (!strcmp(text, "channel beta") || !strcmp(text, "channel stable")) {
    Settings::setBetaChannel(text[8] == 'b');
    out.printf("ok: channel %s\n", text + 8);
  } else if (!strcmp(text, "auto on") || !strcmp(text, "auto off")) {
    Settings::setAutoUpdate(text[6] == 'n');
    out.printf("ok: auto-update %s\n", text + 5);
  } else if (!strcmp(text, "still on") || !strcmp(text, "still off")) {
    Effects::setStill(text[7] == 'n');
    out.printf("ok: test picture %s\n", text + 6);
  } else if (!strcmp(text, "crash")) {
    out.println("crashing now");
    out.flush();
    delay(100);
    abort();
  } else {
    out.println("commands: info, ota, channel beta|stable, auto on|off, still on|off, crash");
  }
}

}  // namespace Console
