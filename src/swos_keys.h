// swos_keys.h - the keyboard's pad buttons, [swos.keys] in SWOSX.toml.
//
// Every pad button has a setting holding the keys that press it, separated by commas, by
// ReXGlue's key names (Control, Shift, Alt, Return, Space, Backspace, Escape, Up, A..Z, 0..9,
// F1..F24, Numpad0.., Tab, ...; Ctrl and Enter are taken too). Empty = no key. The F4 settings
// window shows them as text fields (ReXGlue's "press a key" field cannot take Control, Shift or
// Alt alone, which the defaults need). A change there applies at once and is written into
// SWOSX.toml in place (src/swos_config.h), so it needs no Save.
//
// a_menu: keys that are A only on the menu screens (XUI keystrokes), not in a match: Return by
// default, as Enter has always been. Return held with Alt is never A: Alt+Enter switches the
// window mode (src/swos_window.h).
#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cctype>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include <rex/input_keys.h>
#include <rex/setting.h>

#include "swos_config.h"

namespace swoskeys {

constexpr uint16_t kUp = 0x0001, kDown = 0x0002, kLeft = 0x0004, kRight = 0x0008;
constexpr uint16_t kStart = 0x0010, kBack = 0x0020, kLB = 0x0100, kRB = 0x0200;
constexpr uint16_t kA = 0x1000, kB = 0x2000, kX = 0x4000, kY = 0x8000;

class Settings final : public rex::SettingOwner {
 public:
  Settings() : SettingOwner("swos.keys") {}

  REX_SETTING(std::string, a, "Control", "A: shoot, choose in menus");
  REX_SETTING(std::string, a_menu, "Return", "A on the menu screens only, not in a match");
  REX_SETTING(std::string, b, "Space, Backspace", "B: save a highlight in a replay, back in menus");
  REX_SETTING(std::string, x, "", "X");
  REX_SETTING(std::string, y, "S", "Y: match statistics");
  REX_SETTING(std::string, lb, "Shift", "LB: second fire button, bench");
  REX_SETTING(std::string, rb, "", "RB");
  REX_SETTING(std::string, start, "Escape", "START: pause menu");
  REX_SETTING(std::string, back, "R", "BACK: replay");
  REX_SETTING(std::string, up, "Up", "D pad up");
  REX_SETTING(std::string, down, "Down", "D pad down");
  REX_SETTING(std::string, left, "Left", "D pad left");
  REX_SETTING(std::string, right, "Right", "D pad right");
};

inline Settings& Get() {
  static Settings owner;
  return owner;
}

// "Control, Return" -> Windows virtual key codes (ReXGlue's VirtualKey values are those codes)
inline std::vector<int> ParseKeys(const std::string& text) {
  std::vector<int> out;
  size_t o = 0;
  while (o <= text.size()) {
    size_t e = text.find(',', o);
    if (e == std::string::npos) e = text.size();
    std::string n = text.substr(o, e - o);
    while (!n.empty() && std::isspace(uint8_t(n.front()))) n.erase(n.begin());
    while (!n.empty() && std::isspace(uint8_t(n.back()))) n.pop_back();
    o = e + 1;
    if (n.empty()) continue;
    std::string lower = n;
    for (char& c : lower) c = char(std::tolower(uint8_t(c)));
    int vk = 0;
    if (lower == "ctrl" || lower == "control") vk = VK_CONTROL;
    else if (lower == "shift") vk = VK_SHIFT;
    else if (lower == "alt") vk = VK_MENU;
    else if (lower == "enter" || lower == "return") vk = VK_RETURN;
    else {
      rex::VirtualKey k = rex::ParseVirtualKey(n);
      if (k == rex::VirtualKey::kNone && n.size() == 1) k = rex::ParseVirtualKey(std::string(1, char(std::toupper(uint8_t(n[0])))));
      vk = int(k);
    }
    if (vk) out.push_back(vk);
  }
  return out;
}

struct Binding {
  uint16_t bit;
  rex::Setting<std::string>* setting;
  std::string text;  // as last seen
  std::vector<int> keys;
};

class Table {
 public:
  // the buttons held now; menu: the a_menu keys count too
  uint16_t Buttons(bool menu) {
    std::lock_guard lock(mutex_);
    Refresh();
    const bool alt = Down(VK_MENU);
    uint16_t b = 0;
    for (Binding& k : bindings_)
      for (int vk : k.keys)
        if (Down(vk) && !(alt && vk == VK_RETURN)) b |= k.bit;
    if (menu)
      for (int vk : menu_.keys)
        if (Down(vk) && !(alt && vk == VK_RETURN)) b |= kA;
    return b;
  }

 private:
  static bool Down(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

  void Refresh() {
    if (bindings_.empty()) {
      Settings& s = Get();
      bindings_ = {{kA, &s.a}, {kB, &s.b}, {kX, &s.x}, {kY, &s.y}, {kLB, &s.lb}, {kRB, &s.rb},
                   {kStart, &s.start}, {kBack, &s.back}, {kUp, &s.up}, {kDown, &s.down},
                   {kLeft, &s.left}, {kRight, &s.right}};
      menu_ = {kA, &s.a_menu};
      for (Binding* k : All()) Load(*k, false);
      return;
    }
    for (Binding* k : All())
      if (k->setting->Get() != k->text) Load(*k, true);
  }

  std::vector<Binding*> All() {
    std::vector<Binding*> v;
    for (Binding& k : bindings_) v.push_back(&k);
    v.push_back(&menu_);
    return v;
  }

  // changed: by the F4 window while running -> into SWOSX.toml as well
  static void Load(Binding& k, bool changed) {
    k.text = k.setting->Get();
    k.keys = ParseKeys(k.text);
    if (changed) {
      const std::string& full = k.setting->GetName();  // swos.keys.<name>
      std::string v = k.text;
      for (char& c : v)
        if (c == '\'') c = ' ';
      swosconfig::WriteSetting("swos.keys", full.substr(full.rfind('.') + 1), "'" + v + "'");
    }
  }

  std::mutex mutex_;
  std::vector<Binding> bindings_;
  Binding menu_{};
};

inline Table& Keys() {
  static Table t;
  return t;
}

}  // namespace swoskeys
