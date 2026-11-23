// swos - ReXGlue Recompiled Project

#include "generated/default/swos_funcs.h"

#include <rex/logging/log_category.h>
#include <rex/ppc/hook.h>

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
