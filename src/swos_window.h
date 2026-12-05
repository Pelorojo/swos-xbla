// swos_window.h - Alt+Enter (either Alt, so AltGr too) or F11 switches between window and
// fullscreen (ui.fullscreen).
//
// A small thread looks at the keyboard every 15 ms while the port's window has the focus, so the
// switch works on every screen, also where the game reads no input. ui.fullscreen is a live
// setting: ReXGlue applies the change on its UI thread. The new value is also written into
// SWOSX.toml (src/swos_config.h), so the next start opens the same way. Enter alone stays
// the A button in the menus (src/swos_hooks.cpp leaves it out while Alt is held).
//
// The monitor too: when the window moves onto another monitor, ReXGlue reports it (kMonitorUpdate,
// on its UI thread, where SDL may be asked), and its number goes into SWOSX.toml as ui.monitor
// (1 = SDL's first display), so the next start opens there, in a window or fullscreen. Only the
// file is written: setting ui.monitor live would centre the window on it while it is dragged.
#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <chrono>
#include <thread>

#include <SDL3/SDL_video.h>
#include <rex/settings_registry.h>
#include <rex/ui/ui_event.h>
#include <string>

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

// The number of the monitor the window is on, as ui.monitor counts (1 = the first), or 0. UI thread.
inline int WindowMonitor() {
  int windows = 0;
  SDL_Window** list = SDL_GetWindows(&windows);
  const SDL_DisplayID on = list && windows > 0 ? SDL_GetDisplayForWindow(list[0]) : 0;
  SDL_free(list);
  if (!on) return 0;
  int count = 0;
  SDL_DisplayID* displays = SDL_GetDisplays(&count);
  int number = 0;
  for (int i = 0; displays && i < count; ++i)
    if (displays[i] == on) number = i + 1;
  SDL_free(displays);
  return number;
}

class MonitorKeeper : public rex::ui::IUIEventListener {
 public:
  void OnUIEvent(const rex::ui::UIEvent& event) override {
    if (event.GetType() != rex::ui::UIEvent::Type::kMonitorUpdate) return;
    const int now = WindowMonitor();
    if (now <= 0 || now == written_) return;
    if (written_ < 0) {  // the first report: what the file already says needs no write
      auto found = REX_SETTINGS().Find("ui.monitor");
      if (found && (*found)->GetText() == std::to_string(now)) {
        written_ = now;
        return;
      }
    }
    swosconfig::WriteSetting("ui", "monitor", std::to_string(now));
    written_ = now;
  }
  void OnInputEvent(rex::InputEvent&) override {}

 private:
  int written_ = -1;
};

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
