// swos - ReXGlue Recompiled Project

#include "generated/default/swos_funcs.h"

#include <rex/logging/log_category.h>
#include <rex/ppc/hook.h>
#include <rex/ppc/midasm.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <deque>
#include <set>
#include <string>

#include "swos_record.h"
#include "swos_xrp.h"
#include "swos_xrp_play.h"
#include "swos_saves.h"

// --- result panel: close as soon as play resumes ----------------------------
//
// The original game shows the result (teams, score, scorers) at every stoppage
// and hides it the moment play restarts: the restart code negates resultTimer
// and updateResult() then hides the sprites (see SWOS United update_players.c
// and game_timers.c). That logic still exists in this port: sub_82179F90 is
// updateResult(), resultTimer is the s16 at 0x82543858, and it is cleared on
// restart as before.
//
// The XBLA version added its own HUD panel on top. When the result is shown,
// updateResult() calls sub_820B3AB8 -> sub_820B3890 on the HUD object (pointer
// at 0x824E30C8), which converts the timer into seconds (x 1/60) and stores
// them in the panel. sub_820AD328 then counts that down every frame on its own
// and only clears the active flag when it reaches zero. Nothing tells the panel
// that play has resumed, so it stays up to 3 s (5 s at half time) into live play.
//
// Fix: while play is running (gameState 100), close an active panel the same
// way sub_820AD328 does when its time runs out (time = 0, active = 0); the
// panel then slides out with its normal animation. During a stoppage nothing
// changes, so a slow CPU restart still shows the result as before.

namespace {
constexpr u32 kGameState = 0x824F20F0;      // u16, read by updateResult as 8432(r15)
constexpr u16 kGameStateInPlay = 100;
constexpr u32 kHudObjectPtr = 0x824E30C8;   // u32 pointer to the XBLA HUD object
constexpr u32 kPanelTimeLeft = 2708;        // f32 seconds left, counted down per frame
constexpr u32 kPanelActive = 2712;          // u8, 1 while the result panel is up

u16 LoadU16(const u8* base, u32 addr) {
  const u8* p = base + addr;
  return static_cast<u16>((p[0] << 8) | p[1]);
}

u32 LoadU32(const u8* base, u32 addr) {
  const u8* p = base + addr;
  return (u32{p[0]} << 24) | (u32{p[1]} << 16) | (u32{p[2]} << 8) | u32{p[3]};
}

void CloseResultPanelIfInPlay(u8* base) {
  if (LoadU16(base, kGameState) != kGameStateInPlay) return;

  const u32 hud = LoadU32(base, kHudObjectPtr);
  if (hud == 0) return;

  u8* active = base + hud + kPanelActive;
  if (*active == 0) return;

  u8* time_left = base + hud + kPanelTimeLeft;  // big endian 0.0f is all zero bytes
  time_left[0] = time_left[1] = time_left[2] = time_left[3] = 0;
  *active = 0;
}
}  // namespace

extern "C" void __imp__sub_82179F90(PPCContext& ctx, u8* base);

REX_HOOK_RAW(sub_82179F90) {
  __imp__sub_82179F90(ctx, base);
  CloseResultPanelIfInPlay(base);
}

// --- debug: log the recolour shader's hue table (SWOS_HUE_LOG) ---------------
//
// Off unless the environment variable SWOS_HUE_LOG is set (to anything). Kept until the
// replayer's hair/skin hue offset is settled, then this hook can go.
//
// sub_820B0A98(effect, list) fills Recolour.fx's float4 hues[16] (on its own stack frame at
// r1-432+112, 16 bytes each) from a 16-entry DOS colour table (s16 each; list 0 = the default
// table, palette entries 0-15) and the DOS palette at hud+452 (6-bit R,G,B per entry). Every
// distinct table is written once to swos_hues.log next to the executable: per entry the colour
// index, the palette RGB (x4 as the game does) and the hues values x (hue), y (saturation),
// z (value). Used to check the replayer's HLS lookup against the real values.

namespace {
float LoadF32(const u8* base, u32 addr) {
  const u32 v = LoadU32(base, addr);
  float f;
  std::memcpy(&f, &v, 4);
  return f;
}

bool HueLogEnabled() {
  static const bool on = std::getenv("SWOS_HUE_LOG") != nullptr;
  return on;
}

void LogHues(const u8* base, u32 list, u32 sp) {
  static std::set<std::string> seen;
  std::string key = list ? "" : "default";
  if (list)
    for (int i = 0; i < 16; ++i) key += std::to_string(static_cast<i16>(LoadU16(base, list + i * 2))) + ",";
  if (!seen.insert(key).second) return;
  FILE* f = std::fopen("swos_hues.log", "a");
  if (!f) return;
  const u32 hud = LoadU32(base, kHudObjectPtr);
  std::fprintf(f, "table %s (list 0x%08X)\n", key.c_str(), list);
  const u32 hues = sp - 432 + 112;
  for (int i = 0; i < 16; ++i) {
    const int idx = list ? static_cast<i16>(LoadU16(base, list + i * 2)) : i;
    int r = -1, g = -1, b = -1;
    if (hud && idx >= 0 && idx < 256) {
      r = base[hud + 452 + idx * 3] * 4;
      g = base[hud + 453 + idx * 3] * 4;
      b = base[hud + 454 + idx * 3] * 4;
    }
    std::fprintf(f, "  %2d -> %3d  rgb(%3d,%3d,%3d)  x=%.6f y=%.6f z=%.6f w=%.6f\n", i, idx, r, g, b,
                 LoadF32(base, hues + i * 16), LoadF32(base, hues + i * 16 + 4),
                 LoadF32(base, hues + i * 16 + 8), LoadF32(base, hues + i * 16 + 12));
  }
  std::fclose(f);
}
}  // namespace

extern "C" void __imp__sub_820B0A98(PPCContext& ctx, u8* base);

REX_HOOK_RAW(sub_820B0A98) {
  const u32 list = ctx.r4.u32;
  const u32 sp = ctx.r1.u32;
  __imp__sub_820B0A98(ctx, base);
  if (HueLogEnabled()) LogHues(base, list, sp);
}

// --- crowd: the side stands cheer with their team ----------------------------
//
// Every fan has a side from the stadium's seat table (fan+52): 0 top stand, 1 bottom, 2 side
// stands. Its state machine sub_820A9AE8 (r3 = crowd object, r4 = fan) reads the side's mood at
// crowd + (side + 14005) * 4 - but only sides 0 and 1 have a mood slot there; for side 2 that
// address is already side 0's mood timer (a float), which never reads as mood 1, so the side
// stands never cheer. They are drawn in the bottom stand's colours (the shared "crowd_home"
// texture, coloured from side 1 only), so they are its fans: while a side-2 fan is updated, the
// slot it reads holds side 1's mood, and the timer is put back right after. sub_820A9AE8 only
// reads that slot; the side's own texture group (also from fan+52) stays untouched.

namespace {
constexpr u32 kFanSide = 52;
constexpr u32 kCrowdMood = 14005 * 4;  // + side * 4

void StoreU32(u8* base, u32 addr, u32 v) {
  u8* p = base + addr;
  p[0] = static_cast<u8>(v >> 24);
  p[1] = static_cast<u8>(v >> 16);
  p[2] = static_cast<u8>(v >> 8);
  p[3] = static_cast<u8>(v);
}
}  // namespace

extern "C" void __imp__sub_820A9AE8(PPCContext& ctx, u8* base);

REX_HOOK_RAW(sub_820A9AE8) {
  const u32 crowd = ctx.r3.u32;
  const u32 fan = ctx.r4.u32;
  if (crowd == 0 || fan == 0 || LoadU32(base, fan + kFanSide) != 2) {
    __imp__sub_820A9AE8(ctx, base);
    return;
  }
  const u32 slot = crowd + kCrowdMood + 2 * 4;
  const u32 saved = LoadU32(base, slot);
  StoreU32(base, slot, LoadU32(base, crowd + kCrowdMood + 1 * 4));
  __imp__sub_820A9AE8(ctx, base);
  StoreU32(base, slot, saved);
}

// --- HUD: the top-left score box sits at the 16:9 edge ------------------------
//
// sub_820B0CD8 sets the screen-space HUD layers (ScreenSpace, GameScore, ScreenSpace2, Borders) up
// in a virtual 320x256 4:3 area, centred: their origin is (W - 320) / 2, W being the virtual width
// (256 * aspect in the enhanced widescreen view, 320 otherwise; stored at game+1236). The top-left
// box (match time + player name, ScreenSpace2) is drawn by sub_820B3438 with fixed x values from 0,
// through sub_820AD488 (box sprite: f1 = x) and sub_820AA1A0 (text: r6 = x). While that function
// runs, x is moved left by how much wider than 4:3 (W = 256 * 4/3) the screen is, up to 16:9:
// (min(W, 256 * 16/9) - 256 * 4/3) / 2. A 4:3 screen keeps the original layout; at 16:9 the box
// keeps its original distance from the edge, now the screen's edge; wider screens keep it at the
// edge of the centred 16:9 area. (The minutes are text too, right-aligned via a measuring call
// of sub_820AA1A0 with layer 0 - that one is left alone, or the width comes out wrong.)
// The result panel (GameScore, sub_820B2F40) is centred already; only its background, one 320-wide
// sub_820AD488 rectangle, is widened to the same 16:9 area.

namespace {
constexpr u32 kGameObject = 0x824E30C8;  // same global as kHudObjectPtr
constexpr u32 kVirtualWidth = 1236;      // f32, set by sub_820B0CD8
float g_hudShiftX = 0.0f;
float g_hudWidenX = 0.0f;

float TopLeftHudShift(const u8* base) {
  const u32 game = LoadU32(base, kGameObject);
  if (game == 0) return 0.0f;
  const u32 bits = LoadU32(base, game + kVirtualWidth);
  float w;
  std::memcpy(&w, &bits, 4);
  if (!(w > 0.0f && w < 4096.0f)) return 0.0f;
  const float wide = 256.0f * 16.0f / 9.0f;
  const float narrow = 256.0f * 4.0f / 3.0f;
  const float shift = ((w < wide ? w : wide) - narrow) * 0.5f;
  return shift > 0.0f ? shift : 0.0f;
}
}  // namespace

extern "C" void __imp__sub_820B3438(PPCContext& ctx, u8* base);
extern "C" void __imp__sub_820AD488(PPCContext& ctx, u8* base);
extern "C" void __imp__sub_820AA1A0(PPCContext& ctx, u8* base);

REX_HOOK_RAW(sub_820B3438) {
  g_hudShiftX = TopLeftHudShift(base);
  __imp__sub_820B3438(ctx, base);
  g_hudShiftX = 0.0f;
}

REX_HOOK_RAW(sub_820AD488) {
  if (g_hudShiftX != 0.0f) ctx.f1.f64 -= g_hudShiftX;
  if (g_hudWidenX != 0.0f) {
    ctx.f1.f64 -= g_hudWidenX;
    ctx.f3.f64 += 2.0 * g_hudWidenX;
  }
  __imp__sub_820AD488(ctx, base);
}

extern "C" void __imp__sub_820B2F40(PPCContext& ctx, u8* base);

REX_HOOK_RAW(sub_820B2F40) {
  g_hudWidenX = TopLeftHudShift(base);
  __imp__sub_820B2F40(ctx, base);
  g_hudWidenX = 0.0f;
}


REX_HOOK_RAW(sub_820AA1A0) {
  // (layer 0 = the game only measuring the text's width, e.g. to right-align the minutes: left alone)
  if (g_hudShiftX != 0.0f && ctx.r3.u32 != 0)
    ctx.r6.s64 = static_cast<i32>(ctx.r6.u32) - static_cast<i32>(g_hudShiftX + 0.5f);
  __imp__sub_820AA1A0(ctx, base);
}

// --- keyboard: DOS style controls for player 1 --------------------------------
//
// The title reads pad 0 through sub_82214150 (XInputGetState: r3 = user, r4 = XINPUT_STATE, then
// XamInputGetState). After it, while our window has the focus, the keyboard is added to user 0's
// state as pad buttons - the same buttons the title's own pad->key table (0x82491200) turns into
// the PC version's keys:
//   arrows -> D pad (move), either Ctrl -> A (fire; the table's VK_RSHIFT), either Shift -> LB
//   (the table's VK_RCONTROL: second fire, calls the bench), Space or Backspace -> B (the table's
//   ' ': saves a highlight in a replay; back in menus), Esc -> START (pause menu), R -> BACK ('R', replay), S -> Y ('S', stats).
// Works without a pad too: then the call is made to succeed with only the keyboard in it.
// Menus and the title screen read key presses instead (sub_82214160 = XInputGetKeystroke, r3 = user
// or 255 for any, r5 = XINPUT_KEYSTROKE): the same keys come in there as VK_PAD_* down/up events.
// (ReXGlue's own keyboard pad, hid.mnk_mode, stays off.)

namespace {
constexpr u16 kPadUp = 0x0001, kPadDown = 0x0002, kPadLeft = 0x0004, kPadRight = 0x0008;
constexpr u16 kPadStart = 0x0010, kPadBack = 0x0020, kPadLB = 0x0100;
constexpr u16 kPadA = 0x1000, kPadB = 0x2000, kPadY = 0x8000;

bool WindowFocused() {
  const HWND w = GetForegroundWindow();
  if (!w) return false;
  DWORD pid = 0;
  GetWindowThreadProcessId(w, &pid);
  return pid == GetCurrentProcessId();
}

bool KeyDown(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

// (temporary) keyboard debug log
void KbLog(const char* what, u32 user, u32 keys, u32 focused, u32 result) {
  static std::set<std::string> seen;
  const std::string key = std::string(what) + std::to_string(user) + ":" + std::to_string(keys) + ":" +
                          std::to_string(focused) + ":" + std::to_string(result);
  if (!seen.insert(key).second || seen.size() > 400) return;
  if (FILE* f = std::fopen("swos_kb.log", "a")) {
    std::fprintf(f, "%s user %u keys %04X focused %u result %u\n", what, user, keys, focused, result);
    std::fclose(f);
  }
}


// (temporary) on every F12 press: dump .data/.bss and what its heap pointers point to, to find
// the classic menus' current entry.
void EnterDump(const u8* base) {
  static bool was = false;
  static int n = 0;
  const bool down = KeyDown(VK_F12);
  if (down == was) return;
  was = down;
  if (!down) return;
  constexpr u32 kLo = 0x82490000, kHi = 0x826E4B4C;
  char name[64];
  std::snprintf(name, sizeof name, "swos_dump_%02d.bin", n);
  if (FILE* f = std::fopen(name, "wb")) {
    std::fwrite(base + kLo, 1, kHi - kLo, f);
    std::fclose(f);
  }
  // targets: for every u32 in the range that points outside the image into committed memory,
  // 128 bytes at that address
  std::snprintf(name, sizeof name, "swos_dumpptr_%02d.bin", n);
  if (FILE* f = std::fopen(name, "wb")) {
    std::set<u32> done;
    for (u32 a = kLo; a + 4 <= kHi; a += 4) {
      const u32 v = LoadU32(base, a);
      if (v < 0x10000 || (v >= 0x82000000 && v < 0x82800000) || (v & 3) != 0) continue;
      if (v >= 0xF0000000 || !done.insert(v).second || done.size() > 300000) continue;
      MEMORY_BASIC_INFORMATION mi;
      const u8* h = base + v;
      if (VirtualQuery(h, &mi, sizeof mi) != sizeof mi || mi.State != MEM_COMMIT) continue;
      const u8* end = static_cast<const u8*>(mi.BaseAddress) + mi.RegionSize;
      if (h + 128 > end || (mi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE)) == 0) continue;
      const u32 be = _byteswap_ulong(v);
      std::fwrite(&be, 4, 1, f);
      std::fwrite(h, 1, 128, f);
    }
    std::fclose(f);
  }
  if (FILE* f = std::fopen("swos_kb.log", "a")) {
    std::fprintf(f, "dump %02d gameState %u\n", n, LoadU16(base, 0x824F20F0));
    std::fclose(f);
  }
  ++n;
}

u16 KeyboardButtons() {
  u16 b = 0;
  if (KeyDown(VK_UP)) b |= kPadUp;
  if (KeyDown(VK_DOWN)) b |= kPadDown;
  if (KeyDown(VK_LEFT)) b |= kPadLeft;
  if (KeyDown(VK_RIGHT)) b |= kPadRight;
  if (KeyDown(VK_CONTROL)) b |= kPadA;
  if (KeyDown(VK_SHIFT)) b |= kPadLB;
  if (KeyDown(VK_SPACE) || KeyDown(VK_BACK)) b |= kPadB;
  if (KeyDown(VK_ESCAPE)) b |= kPadStart;
  if (KeyDown('R')) b |= kPadBack;
  if (KeyDown('S')) b |= kPadY;
  return b;
}

// the keyboard's buttons while our window has the focus, and the recorder's autopilot's
u16 HostButtons() {
  u16 b = WindowFocused() ? KeyboardButtons() : 0;
  b |= swosrec::AutopilotButtons();
  return b;
}
}  // namespace

extern "C" void __imp__sub_82214150(PPCContext& ctx, u8* base);

// The pad as the title gets it: the real one, with the keyboard added to user 0's.
static void GivePad(PPCContext& ctx, u8* base, u32 user, u32 state) {
  KbLog("state", user, KeyboardButtons(), WindowFocused(), ctx.r3.u32);
  swosrec::g_base = base;
  if (state != 0 && ctx.r3.u32 == 0) swosrec::NotePad(user, base + state);  // the pad as it is
  if (user != 0 || state == 0 || (!WindowFocused() && !swosrec::Autopilot())) return;
  EnterDump(base);

  static u16 last_keys = 0;
  static u32 changes = 0;
  const u16 keys = HostButtons();
  if (keys != last_keys) {
    last_keys = keys;
    ++changes;
  }
  const bool pad_ok = ctx.r3.u32 == 0;
  if (!pad_ok) {
    if (keys == 0 && changes == 0) return;  // no pad and the keyboard never used: leave it
    std::memset(base + state, 0, 16);       // XINPUT_STATE: packet, buttons, triggers, sticks
    ctx.r3.u64 = 0;
  }
  const u16 buttons = static_cast<u16>(LoadU16(base, state + 4) | keys);
  base[state + 4] = static_cast<u8>(buttons >> 8);
  base[state + 5] = static_cast<u8>(buttons);
  StoreU32(base, state, LoadU32(base, state) + (changes << 16));  // a new packet when keys change
  swosrec::NotePad(0, base + state);
}

REX_HOOK_RAW(sub_82214150) {
  const u32 user = ctx.r3.u32;
  const u32 state = ctx.r4.u32;
  __imp__sub_82214150(ctx, base);
  GivePad(ctx, base, user, state);
  if (state && swosxrpplay::Active()) {  // SWOS_PLAY_XRP: the recorded read instead
    if (WindowFocused() && KeyDown(VK_F10)) {
      swosxrpplay::Stop("F10");
    } else {
      bool ok = false;
      u32 packet = 0;
      if (swosxrpplay::AnswerRead(user, ok, base + state + 4, packet)) {
        ctx.r3.u64 = ok ? 0 : 0x48F;  // ERROR_DEVICE_NOT_CONNECTED
        StoreU32(base, state, packet);
      }
    }
  }
  if (state) swosxrp::NoteRead(user, ctx.r3.u32 == 0, base + state + 4);  // what the title was given
}

namespace {
struct PadKey {
  u16 bit;
  u16 vk_pad;
};
constexpr PadKey kPadKeys[] = {
    {kPadA, 0x5800},    {kPadB, 0x5801},     {kPadY, 0x5803},    {kPadLB, 0x5805},
    {kPadUp, 0x5810},   {kPadDown, 0x5811},  {kPadLeft, 0x5812}, {kPadRight, 0x5813},
    {kPadStart, 0x5814}, {kPadBack, 0x5815},
};
constexpr u16 kKeystrokeDown = 0x0001, kKeystrokeUp = 0x0002;
}  // namespace

extern "C" void __imp__sub_82214160(PPCContext& ctx, u8* base);

REX_HOOK_RAW(sub_82214160) {
  // One down event per press, one up event per release, like a D pad, in one queue shared by the
  // title's polls for any user (255) and for user 0 - each event is taken once, as from a pad.
  static u16 last = 0;
  struct Event {
    u16 vk_pad, flags;
    ULONGLONG time;
  };
  static std::deque<Event> queue;
  // Enter is A here too: these keystrokes only reach the XUI screens (front end, pause menu,
  // dialogs), never the match.
  // (not with Alt held: Alt+Enter switches between window and fullscreen, src/swos_window.h)
  const u16 keys = static_cast<u16>(
      HostButtons() | (WindowFocused() && KeyDown(VK_RETURN) && !KeyDown(VK_MENU) ? kPadA : 0));
  const ULONGLONG now = GetTickCount64();
  auto push = [&](u16 vk, u16 flags) { queue.push_back({vk, flags, now}); };
  for (const PadKey& k : kPadKeys) {
    const bool down = (keys & k.bit) != 0, was = (last & k.bit) != 0;
    if (down && !was) push(k.vk_pad, kKeystrokeDown);
    if (!down && was) push(k.vk_pad, kKeystrokeUp);
  }
  last = keys;
  const u32 user = ctx.r3.u32;
  const u32 out = ctx.r5.u32;
  // Events not taken within 300 ms are dropped, or a press would come out seconds later, behind
  // stale ones, on a screen that does not poll for keystrokes.
  auto evlog = [&](const char* what, u16 vk, u16 flags) {  // (temporary)
    if (FILE* f = std::fopen("swos_kb.log", "a")) {
      std::fprintf(f, "%llu %s user %u vk %04X flags %u poll %08X from %08X\n", now, what, user, vk, flags,
                   ctx.r4.u32, static_cast<u32>(ctx.lr));
      std::fclose(f);
    }
  };
  while (!queue.empty() && now - queue.front().time > 300) {
    evlog("dropped", queue.front().vk_pad, queue.front().flags);
    queue.pop_front();
  }
  // Only polls that ask for pad events (flags bit 0, XINPUT_FLAG_GAMEPAD) get them: sub_821647F0
  // polls every frame for keyboard events only (flags 2) and would swallow them before a menu
  // (sub_820A6768 / sub_820A1058: active pad, flags 1) or sub_820906E0 (any, 255) sees them.
  const u32 flags_in = ctx.r4.u32;
  if (!queue.empty() && out != 0 && (user == 0 || user == 255) && (flags_in & 1) != 0) {
    const u16 vk = queue.front().vk_pad, flags = queue.front().flags;
    queue.pop_front();
    evlog("given", vk, flags);
    u8* p = base + out;  // XINPUT_KEYSTROKE: VirtualKey, Unicode, Flags (u16), UserIndex, HidCode
    p[0] = static_cast<u8>(vk >> 8);
    p[1] = static_cast<u8>(vk);
    p[2] = p[3] = 0;
    p[4] = static_cast<u8>(flags >> 8);
    p[5] = static_cast<u8>(flags);
    p[6] = 0;
    p[7] = 0;
    ctx.r3.u64 = 0;
    return;
  }
  __imp__sub_82214160(ctx, base);
}

// --- recorder: one record per iteration of the match loop -----------------------
//
// sub_8216F090 is the match function. Its frame loop starts at 0x8216F780: the pause check, which
// comes back to itself while the game is paused, and behind it at 0x8216F7FC the frame's work,
// whose end branches back to 0x8216F780. The record is written at 0x8216F7FC, once per frame: the
// state the frame starts from - the first one the state the match begins with, each later one
// the state after one more frame.

REX_MIDASM_HOOK(RecordMatchLoopTop, (PPCContext& ctx)) {
  (void)ctx;
  if (swosrec::g_base) {
    swosxrp::FrameOpen(swosrec::g_base);
    swosxrpplay::CheckSim();
  }
  if (swosrec::g_base) swosrec::OnMatchFrame(swosrec::g_base);
}
REX_MIDASM_AT(RecordMatchLoopTop, 0x8216F800, before, ctx);

// --- recorder: the view a sprite's "on screen" is tested against ------------------
//
// Sprite+84 is set in the sprite pass (sub_82197A68) from sub_820AE098(x, y - z, width, height),
// which asks the renderer (sub_821561B8): with the view's offset (ox, oy) and scale (sx, sy) from
// sub_8215AEC0 and the screen size (W, H), a sprite is on screen when
//   -width * sx < ox + x * sx < W   and   -height * sy < oy + y * sy < H.
// The four numbers of the last such test go into view.bin, one record per match frame.
extern "C" void __imp__sub_820AE098(PPCContext& ctx, u8* base);
extern "C" void __imp__sub_8215AEC0(PPCContext& ctx, u8* base);
static bool g_inOnScreenTest = false;
REX_HOOK_RAW(sub_820AE098) {
  g_inOnScreenTest = true;
  __imp__sub_820AE098(ctx, base);
  g_inOnScreenTest = false;
}
REX_HOOK_RAW(sub_8215AEC0) {
  const u32 out[4] = {ctx.r4.u32, ctx.r5.u32, ctx.r6.u32, ctx.r7.u32};
  __imp__sub_8215AEC0(ctx, base);
  if (g_inOnScreenTest)
    for (int i = 0; i < 4; ++i) std::memcpy(swosrec::g_view[i], base + out[i], 4);
}

// --- recorder: who draws from Rand ------------------------------------------------
// rand.txt, one line per call of Rand (sub_82164B50) while a match is recorded: the record the
// frame started from, and the address the call returns to.
extern "C" void __imp__sub_82164B50(PPCContext& ctx, u8* base);
REX_HOOK_RAW(sub_82164B50) {
  if (swosrec::g_frame && !swosrec::Dir().empty()) {
    static FILE* f = std::fopen((swosrec::Dir() + "\\rand.txt").c_str(), "w");
    if (f) std::fprintf(f, "%u %08X\n", swosrec::g_frame - 1, static_cast<u32>(ctx.lr));
  }
  __imp__sub_82164B50(ctx, base);
}

// --- .XRP: every match recorded (src/swos_xrp.h, docs/XRP_FORMAT.md) -------------------------
//
// A recording starts with the first iteration of the match loop (swosxrp::FrameOpen at
// 0x8216F800) and takes a frame after each sprite pass sub_82197A68 that follows one - the
// sorted sprite list then holds exactly what the frame drew. The instant replay and the
// highlights run the same sprite pass but not the loop, so they are never recorded. It is
// written when the match function sub_8216F090 calls the result screen sub_820B6FA8 (its only
// caller; every way out of the match loop passes it), and the function returning ends it too.
extern "C" void __imp__sub_820B6FA8(PPCContext& ctx, u8* base);
REX_HOOK_RAW(sub_820B6FA8) {
  const bool playback = swosxrpplay::Active();
  swosxrpplay::Stop("the match is over");
  swosxrp::MatchEnd(base, playback);
  __imp__sub_820B6FA8(ctx, base);
}

extern "C" void __imp__sub_8216F090(PPCContext& ctx, u8* base);
REX_HOOK_RAW(sub_8216F090) {
  swosxrpplay::OnMatchEntry(base);  // SWOS_PLAY_XRP: this match becomes the recorded one
  swosxrp::NoteMatchEntry(base);    // XENT
  __imp__sub_8216F090(ctx, base);
  const bool playback = swosxrpplay::Active();
  swosxrpplay::Stop("the match function returned");
  swosxrp::MatchEnd(base, playback);
}

extern "C" void __imp__sub_82197A68(PPCContext& ctx, u8* base);
REX_HOOK_RAW(sub_82197A68) {
  __imp__sub_82197A68(ctx, base);
  swosxrp::CaptureFrame(base);
  swosxrpplay::CheckFrame();
  // (tests: SWOS_XRP_STOP=<frames> writes the recording after that many frames, the match goes on)
  static const long stopAt = std::getenv("SWOS_XRP_STOP") ? std::atol(std::getenv("SWOS_XRP_STOP")) : 0;
  if (stopAt > 0 && swosxrp::g_rec.on && long(swosxrp::g_rec.offsets.size()) >= stopAt) {
    const bool playback = swosxrpplay::Active();
    swosxrpplay::Stop("SWOS_XRP_STOP");
    swosxrp::MatchEnd(base, playback);
  }
}

// --- the saves as single files (src/swos_saves.h) --------------------------------------------
//
// The game's save class opens its package and user.dat for every use (sub_8215D4F0, r4 = mode)
// and closes both after (sub_8215CAB8); between the two the file is the game's.
namespace {
u32 g_saveMode = 0;
}
extern "C" void __imp__sub_8215D4F0(PPCContext& ctx, u8* base);
REX_HOOK_RAW(sub_8215D4F0) {
  g_saveMode = ctx.r4.u32;
  swossaves::BeforeOpen();
  __imp__sub_8215D4F0(ctx, base);
}

extern "C" void __imp__sub_8215CAB8(PPCContext& ctx, u8* base);
REX_HOOK_RAW(sub_8215CAB8) {
  __imp__sub_8215CAB8(ctx, base);
  swossaves::AfterClose(g_saveMode);
  g_saveMode = 0;
}
