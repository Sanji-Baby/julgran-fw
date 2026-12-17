// button.h — BOOT button (GPIO9): short press, 3 s hold, 10 s hold
#pragma once
#include <stdint.h>

enum class ButtonEvent : uint8_t {
  None,
  Short,         // released before 1 s: next effect
  Setup,         // released between 3 s and 10 s: open setup mode
  FactoryReset,  // fires while still held, at 10 s
};

namespace Button {
void begin();
ButtonEvent poll(uint32_t now);  // call every loop
bool isPressed();                // debounced state
uint32_t heldMs(uint32_t now);   // 0 when not pressed
}
