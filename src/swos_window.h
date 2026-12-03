// swos_window.h - Alt+Enter (either Alt, so AltGr too) or F11 switches between window and
// fullscreen (ui.fullscreen).
//
// A small thread looks at the keyboard every 15 ms while the port's window has the focus, so the
// switch works on every screen, also where the game reads no input. ui.fullscreen is a live
// setting: ReXGlue applies the change on its UI thread. The new value is also written into
// SWOSX.toml, so the next start opens the same way: only the line `fullscreen = ...` of [ui] is
// changed (a commented one is switched on), the rest of the file and its comments stay. Enter alone stays
// the A button in the menus (src/swos_hooks.cpp leaves it out while Alt is held).
#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <chrono>
#include <fstream>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>
#include <thread>

#include <rex/settings_registry.h>

#include "swos_paths.h"

namespace swoswindow {

inline bool Focused() {
  const HWND w = GetForegroundWindow();
  if (!w) return false;
  DWORD pid = 0;
  GetWindowThreadProcessId(w, &pid);
  return pid == GetCurrentProcessId();
}

// [ui] fullscreen = <on> in the config file, everything else as it is
inline void Remember(bool on) {
  const auto file = swospaths::ConfigFile();
  std::string text;
  {
    std::ifstream in(file, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    text = ss.str();
  }
  const std::string eol = text.find("\r\n") != std::string::npos ? "\r\n" : "\n";
  std::vector<std::string> lines;
  for (size_t o = 0; o <= text.size();) {
    size_t e = text.find('\n', o);
    if (e == std::string::npos) e = text.size();
    std::string l = text.substr(o, e - o);
    if (!l.empty() && l.back() == '\r') l.pop_back();
    lines.push_back(l);
    o = e + 1;
  }
  if (!lines.empty() && lines.back().empty()) lines.pop_back();
  auto trim = [](std::string l) {
    const size_t a = l.find_first_not_of(" \t");
    return a == std::string::npos ? std::string() : l.substr(a);
  };
  const std::string value = std::string("fullscreen = ") + (on ? "true" : "false");
  int ui = -1, end = int(lines.size()), hit = -1;
  for (int i = 0; i < int(lines.size()); ++i) {
    const std::string t = trim(lines[size_t(i)]);
    if (t.rfind("[", 0) == 0) {
      if (ui >= 0 && end == int(lines.size())) end = i;
      if (t.rfind("[ui]", 0) == 0) ui = i;
      continue;
    }
    if (ui < 0 || i > end) continue;
    std::string k = t;
    if (k.rfind("#", 0) == 0) k = trim(k.substr(1));
    if (k.rfind("fullscreen", 0) == 0 && trim(k.substr(10)).rfind("=", 0) == 0) {
      if (hit < 0 || t[0] != '#') hit = i;  // the active line, else the commented one
    }
  }
  if (hit >= 0) {
    lines[size_t(hit)] = value;
  } else if (ui >= 0) {
    lines.insert(lines.begin() + ui + 1, value);
  } else {
    lines.push_back("");
    lines.push_back("[ui]");
    lines.push_back(value);
  }
  std::string out;
  for (const std::string& l : lines) out += l + eol;
  const auto tmp = file.wstring() + L".tmp";
  {
    std::ofstream o(tmp, std::ios::binary | std::ios::trunc);
    o << out;
    if (!o) return;
  }
  std::error_code ec;
  std::filesystem::rename(tmp, file, ec);
}

inline void Toggle() {
  auto found = REX_SETTINGS().Find("ui.fullscreen");
  if (!found) return;
  rex::SettingBase* s = *found;
  const bool on = s->GetText() != "true";
  (void)s->SetText(rex::SettingLayer::kRuntime, on ? "true" : "false");
  Remember(on);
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
