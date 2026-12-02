// swos_record.h - match recorder for the comparison with SWOS United (in the making).
//
// Enabled by environment variables, so a normal run is untouched:
//   SWOS_REC_DIR    folder for the output; the recorder is off without it
//   SWOS_AUTOPILOT  a script of pad presses (below), so a match can be started and "played"
//                   without a person at the pad
//
// What is written: see OnMatchFrame.
#pragma once

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace swosrec {

inline const std::string& Dir() {
  static const std::string dir = [] {
    const char* d = std::getenv("SWOS_REC_DIR");
    return std::string(d ? d : "");
  }();
  return dir;
}

// SWOS_AUTOPILOT is a script: one letter per 700 ms slot, the button held for the first 120 ms.
//   A B Y  the buttons, U D L R  the D pad, S  START, .  nothing; the last letter repeats for ever
//   (so "....AAD.A" ends pressing A in a steady rhythm). The script starts with the first poll.
inline const std::string& Script() {
  static const std::string script = [] {
    const char* v = std::getenv("SWOS_AUTOPILOT");
    return std::string(v ? v : "");
  }();
  return script;
}

inline bool Autopilot() { return !Script().empty(); }

// the pad buttons (XINPUT_GAMEPAD_*) the script holds now
inline u16 AutopilotButtons() {
  if (!Autopilot()) return 0;
  static const ULONGLONG start = GetTickCount64();
  const ULONGLONG t = GetTickCount64() - start;
  if (t % 700 >= 120) return 0;
  const std::string& s = Script();
  const size_t slot = static_cast<size_t>(t / 700);
  switch (s[slot < s.size() ? slot : s.size() - 1]) {
    case 'A': return 0x1000;
    case 'B': return 0x2000;
    case 'Y': return 0x8000;
    case 'U': return 0x0001;
    case 'D': return 0x0002;
    case 'L': return 0x0004;
    case 'R': return 0x0008;
    case 'S': return 0x0010;
    default: return 0;
  }
}

inline u16 Be16(const u8* base, u32 addr) { return static_cast<u16>((base[addr] << 8) | base[addr + 1]); }

// The pad state the title was last given for users 0 and 1 (XINPUT_GAMEPAD: buttons, triggers,
// sticks = 12 bytes, as the guest sees them, big endian), noted by the XInputGetState hook.
inline u8 g_pad[2][12];
inline u32 g_frame = 0;   // the number of the next record: the frame now running is g_frame - 1
inline u8 g_view[4][4];  // big-endian floats: ox, oy, sx, sy of the last on-screen test (view.bin)
inline const u8* g_base = nullptr;  // guest memory, noted by the same hook

inline void NotePad(u32 user, const u8* xinput_state) {
  if (user < 2) std::memcpy(g_pad[user], xinput_state + 4, 12);
}

// The guest memory written every frame: [lo, hi) each. Everything the comparison reads lies in
// these (scripts/xgd_schema.py in SWOS United names the addresses).
struct Range {
  u32 lo, hi;
};
inline constexpr Range kRanges[] = {
    {0x824A5700, 0x824A79C0},  // every sprite (112 bytes each; the list of them is at 0x824AF288)
    {0x824F1100, 0x824F2100},  // Rand's state, gameTime, both TeamGeneralInfo and stats, gameState
    {0x82539C00, 0x82539C80},  // the camera
    {0x8253A560, 0x8253B600},  // both TeamGame (1704 bytes each), substitutes, the goals
};

// Called at the top of every iteration of the match loop.
//
// Output in SWOS_REC_DIR, one match per run:
//   first.bin   the whole .data/.bss range (0x82490000..0x826E4B4C) at record 0: the setup
//   frames.bin  "XGDR", u32 version (2), u32 range count, the ranges (u32 lo, hi each), then per
//               record: u32 number (from 0: the state before the first iteration), 12 + 12 bytes pad state of users 0 and 1, and
//               the ranges' bytes. Header numbers little endian, guest memory as it is (big endian).
inline void OnMatchFrame(const u8* base) {
  if (Dir().empty()) return;
  static u32 frame = 0;
  static FILE* out = nullptr;
  if (!out) {
    out = std::fopen((Dir() + "\\frames.bin").c_str(), "wb");
    if (!out) return;
    std::setvbuf(out, nullptr, _IOFBF, 1 << 20);
    const u32 head[2] = {2, static_cast<u32>(sizeof kRanges / sizeof kRanges[0])};
    std::fwrite("XGDR", 1, 4, out);
    std::fwrite(head, 4, 2, out);
    std::fwrite(kRanges, sizeof(Range), head[1], out);
  }
  if (frame == 0) {
    constexpr u32 kLo = 0x82490000, kHi = 0x826E4B4C;
    if (FILE* f = std::fopen((Dir() + "\\first.bin").c_str(), "wb")) {
      std::fwrite(base + kLo, 1, kHi - kLo, f);
      std::fclose(f);
    }
  }
  std::fwrite(&frame, 4, 1, out);
  ++frame;
  g_frame = frame;
  std::fwrite(g_pad, 1, sizeof g_pad, out);
  {
    static FILE* view = nullptr;
    if (!view) view = std::fopen((Dir() + "\\view.bin").c_str(), "wb");
    if (view) { std::fwrite(g_view, 1, sizeof g_view, view); if (frame % 60 == 0) std::fflush(view); }
  }
  for (const Range& r : kRanges) std::fwrite(base + r.lo, 1, r.hi - r.lo, out);
  if (frame % 60 == 0) std::fflush(out);
}

}  // namespace swosrec
