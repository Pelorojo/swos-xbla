// swos_window.h - Alt+Enter (either Alt, so AltGr too) or F11 switches between window and
// fullscreen (ui.fullscreen).
//
// A small thread looks at the keyboard every 15 ms while the port's window has the focus, so the
// switch works on every screen, also where the game reads no input. ui.fullscreen is a live
// setting: ReXGlue applies the change on its UI thread. The new value is also written into
// SWOSX.toml (src/swos_config.h), so the next start opens the same way. Enter alone stays
// the A button in the menus (src/swos_hooks.cpp leaves it out while Alt is held).
#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <chrono>
#include <thread>

#include <rex/settings_registry.h>

#include "swos_config.h"

namespace swoswindow {

inline bool Focused() {
  const HWND w = GetForegroundWindow();
  if (!w) return false;
  DWORD pid = 0;
  GetWindowThreadProcessId(w, &pid);
  return pid == GetCurrentProcessId();
}

inline void Toggle() {
  auto found = REX_SETTINGS().Find("ui.fullscreen");
  if (!found) return;
  rex::SettingBase* s = *found;
  const bool on = s->GetText() != "true";
  (void)s->SetText(rex::SettingLayer::kRuntime, on ? "true" : "false");
  swosconfig::WriteSetting("ui", "fullscreen", on ? "true" : "false");
}

inline void Start() {
  std::thread([] {
    bool was = false;
    for (;;) {
      std::this_thread::sleep_for(std::chrono::milliseconds(15));
      auto key = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
      const bool down = Focused() && ((key(VK_MENU) && key(VK_RETURN)) || key(VK_F11));
      if (down && !was) Toggle();
      was = down;
    }
  }).detach();
}

}  // namespace swoswindow
