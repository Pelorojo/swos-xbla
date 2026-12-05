// swos_keys.h - the keyboard, [swos.keys] in SWOSX.toml: keys by what they do.
//
// In a match the game works through PC key codes: a table per player at 0x82491200 + player *
// 504 (18 entries of 28 bytes, +4 the pad buttons that press that key), filled from the control
// scheme the player chose on the game's CONTROLS screen (docs/CONTROL_SCHEMES.md). A key here is
// bound to such a function (fire, second fire, save highlight, ...), and the port presses the pad
// button that player 1's table has for it now, so a key does the same in every scheme. The menus
// (XUI screens) are always A = choose, B = back: menu_* keys. D pad and START are the same
// everywhere.
//
// Each setting holds keys separated by commas, by ReXGlue's key names (Control, Shift, Alt,
// Return, Space, Backspace, Escape, Up, A..Z, 0..9, F1..F24, Numpad0.., Tab, ...; Ctrl and Enter
// are taken too). Empty = no key. The F4 settings window shows them as text fields (ReXGlue's
// "press a key" field cannot take Control, Shift or Alt alone, which the defaults need). A change
// there applies at once and is written into SWOSX.toml in place (src/swos_config.h). Return held
// with Alt is never a key here: Alt+Enter switches the window mode (src/swos_window.h).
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
constexpr uint16_t kLeftThumb = 0x0040;  // the left stick's click: in none of the game's schemes

// the pad buttons a player's key table has for an entry now (+4 of the entry, big-endian): what
// the control scheme chosen for that player presses for that function
inline uint16_t SchemeButtons(const uint8_t* base, uint32_t player, int entry) {
  const uint8_t* p = base + 0x82491204u + player * 504u + uint32_t(entry) * 28u;
  return uint16_t(p[2] << 8 | p[3]);
}
// the bench: PC keys PgUp (entry 10) / PgDn (11), one for each player's side; RB in the game's
// default scheme (a match played by hand and recorded, the bench called with RB)
constexpr int kEntryBench = 10, kEntryBench2 = 11;
inline uint16_t BenchButtons(const uint8_t* base, uint32_t player) {
  const uint16_t m = SchemeButtons(base, player, kEntryBench);
  return m ? m : SchemeButtons(base, player, kEntryBench2);
}

// A two-button joystick's second button, mapped to the left stick's click (gamecontrollerdb.txt):
// as in the DOS version it calls the bench in a match, whatever the scheme, and is B (back) in the
// menus (the keystroke hook). On a real pad the click does the same.
inline uint16_t SecondButton(uint16_t buttons, const uint8_t* base, uint32_t player) {
  if (!(buttons & kLeftThumb)) return buttons;
  return uint16_t((buttons & ~kLeftThumb) | BenchButtons(base, player));
}

class Settings final : public rex::SettingOwner {
 public:
  Settings() : SettingOwner("swos.keys") {}

  // in a match, by the game's own functions (whatever pad button the scheme has for them)
  REX_SETTING(std::string, fire, "Control", "Fire");
  REX_SETTING(std::string, bench, "Shift", "Call the bench (when the ball is out of play)");
  REX_SETTING(std::string, highlight, "Space", "Save a highlight (in a replay)");
  REX_SETTING(std::string, replay, "R", "Replay");
  REX_SETTING(std::string, stats, "S", "Match statistics");
  REX_SETTING(std::string, fire2, "", "PC key Right Ctrl, LB in every scheme (what it does is not known yet)");
  REX_SETTING(std::string, f2, "", "PC key F2, right stick click (not known yet)");
  // everywhere
  REX_SETTING(std::string, pause, "Escape", "START: pause menu");
  REX_SETTING(std::string, up, "Up", "D pad up");
  REX_SETTING(std::string, down, "Down", "D pad down");
  REX_SETTING(std::string, left, "Left", "D pad left");
  REX_SETTING(std::string, right, "Right", "D pad right");
  // menus
  REX_SETTING(std::string, menu_select, "Return, Control", "Menus: A, choose");
  REX_SETTING(std::string, menu_back, "Backspace, Space", "Menus: B, back");
  REX_SETTING(std::string, menu_x, "X", "Menus: X");
  REX_SETTING(std::string, menu_y, "Y", "Menus: Y");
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
  uint16_t bit;      // a fixed pad button, or 0:
  int entry = -1;    // the game's key table entry (and entry2, the other player's key of a pair)
  int entry2 = -1;
  bool menu = false;  // menus only (else: matches only when it has an entry, everywhere when fixed)
  rex::Setting<std::string>* setting;
  std::string text;  // as last seen
  std::vector<int> keys;
};

class Table {
 public:
  // the buttons held now for player 1: menu = a menu screen's keystrokes, else a match's pad
  // state; base: guest memory (the key table), null = no match functions
  uint16_t Buttons(bool menu, const uint8_t* base) {
    std::lock_guard lock(mutex_);
    Refresh();
    const bool alt = Down(VK_MENU);
    uint16_t b = 0;
    for (Binding& k : bindings_) {
      if (k.menu != menu && (k.entry >= 0 || k.menu)) continue;
      bool held = false;
      for (int vk : k.keys)
        if (Down(vk) && !(alt && vk == VK_RETURN)) held = true;
      if (!held) continue;
      if (k.entry < 0) {
        b |= k.bit;
      } else if (base) {
        uint16_t m = Mask(base, k.entry);
        if (!m && k.entry2 >= 0) m = Mask(base, k.entry2);
        b |= m;
      }
    }
    return b;
  }

 private:
  static bool Down(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

  // the pad buttons player 1's key table has for an entry now
  static uint16_t Mask(const uint8_t* base, int entry) { return SchemeButtons(base, 0, entry); }

  void Refresh() {
    if (bindings_.empty()) {
      Settings& s = Get();
      auto fn = [](rex::Setting<std::string>* st, int e, int e2 = -1) {
        Binding b;
        b.bit = 0;
        b.setting = st;
        b.entry = e;
        b.entry2 = e2;
        return b;
      };
      auto fixed = [](rex::Setting<std::string>* st, uint16_t bit, bool menu = false) {
        Binding b;
        b.bit = bit;
        b.setting = st;
        b.menu = menu;
        return b;
      };
      bindings_ = {fn(&s.fire, 4), fn(&s.bench, kEntryBench, kEntryBench2), fn(&s.highlight, 14),
                   fn(&s.replay, 6), fn(&s.stats, 13), fn(&s.fire2, 15), fn(&s.f2, 17),
                   fixed(&s.pause, kStart), fixed(&s.up, kUp), fixed(&s.down, kDown),
                   fixed(&s.left, kLeft), fixed(&s.right, kRight),
                   fixed(&s.menu_select, kA, true), fixed(&s.menu_back, kB, true),
                   fixed(&s.menu_x, kX, true), fixed(&s.menu_y, kY, true)};
      for (Binding* k : All()) Load(*k, false);
      return;
    }
    for (Binding* k : All())
      if (k->setting->Get() != k->text) Load(*k, true);
  }

  std::vector<Binding*> All() {
    std::vector<Binding*> v;
    for (Binding& k : bindings_) v.push_back(&k);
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
};

inline Table& Keys() {
  static Table t;
  return t;
}

}  // namespace swoskeys
