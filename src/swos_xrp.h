// swos_xrp.h - whole-match recordings in the .XRP format (docs/XRP_FORMAT.md).
//
// Every match is recorded: from the first iteration of the match loop, per iteration the state
// and pads at its top (XSIM, XPAD) and the picture its sprite pass drew (FRMS), written when the result screen comes up (the match is over or was
// quit). The file goes to replays\LATEST.XRP (Documents\SWOSX) and, with [swos] auto_save on, to
// a dated copy.
//
// The chunks shared with SWOS United's .SRP (META, FRMS, SEEK, CHAP) are laid out exactly as
// that game's src/srp_writer.c lays them out; XPAD is this format's own.
#pragma once

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "swos_paths.h"
#include "swos_settings.h"
#include "swos_record.h"  // swosrec::g_pad: the pad state the game last read

#include "miniz_port.h"

namespace swosxrp {

// ---- where things live in the game (big-endian guest memory) --------------------------------
constexpr uint32_t kSortedSprites = 0x82539CC8;  // pointers, back to front (sub_82197A68)
constexpr uint32_t kNumSprites = 0x82538EAC;     // u16
constexpr uint32_t kGraphicsTable = 0x824AF27C;  // pointer to the table of SpriteGraphics pointers
constexpr uint32_t kCameraX = 0x82539C50, kCameraY = 0x82539C58;  // whole pixels (s16)
constexpr uint32_t kTeam1Goals = 0x8253B4A0, kTeam2Goals = 0x8253B4A4;  // u16
constexpr uint32_t kCrowdState = 0x82671AD0;                           // u16
constexpr uint32_t kClockUnits = 0x824F1E64, kClockTens = 0x824F1E65, kClockHundreds = 0x824F1E66;
constexpr uint32_t kAdvertLine = 0x824F1E78;  // u16
constexpr uint32_t kGameState = 0x824F20F0;   // u16
constexpr uint32_t kHalfNumber = 0x824F2124;  // u16: 1, 2 (extra time: 1, 2 again)
constexpr uint32_t kPitch = 0x825433C0, kMaxSubstitutes = 0x8253B304;  // u16
constexpr uint32_t kGameName = 0x8253B2B0, kGameRound = 0x8253B2D8;    // 40 bytes each
constexpr uint32_t kTopTeamGame = 0x8253A560, kBottomTeamGame = 0x8253AC08;

// Sprite fields (SWOS United's Sprite, rgd_schema.py)
constexpr uint32_t kSprX = 30, kSprY = 34, kSprZ = 38, kSprDestX = 58, kSprDestY = 60, kSprImage = 70;
// SpriteGraphics: centre
constexpr uint32_t kGfxCentreX = 16, kGfxCentreY = 18;

constexpr int kDosToAmiga = 114;   // DOS sprite numbers are SWOS United's (Amiga) + 114
constexpr int kHudZ = 8000;        // sprites at z >= this are the screen-pinned HUD
constexpr int kMaxSprites = 78;    // as SWOS United's _sortedSprites
constexpr uint16_t kTickRate = 60;

constexpr uint32_t kTeamBytes = 1018;
constexpr uint32_t kMetaBytes = 2 + 2 + 2 + 2 + 4 + 32 + 4 + 2 + 2 + 2 + 40 + 40 + 2 * kTeamBytes;
constexpr uint32_t kMetaScoreOff = 2 + 2 + 2 + 2 + 4 + 32;
constexpr uint32_t kFrameHead = 20, kSpriteBytes = 6, kPadBytes = 12;
constexpr uint32_t kSeekInterval = 50;

// ---- the match's own state: XSET (once, at the start) and XSIM (every iteration) -------------
// Both are lists of guest memory pieces (docs/XRP_FORMAT.md): what SWOS United's replay rig needs
// to rebuild the match and replay it from XPAD (scripts/xgd_convert.py names the addresses).
struct Piece {
  uint32_t addr, len;
};
constexpr uint32_t kMatchTeams = 0x8266B70C;  // 2 pointers to the TeamFiles the match was given
constexpr uint32_t kTeamFileBytes = 684;
inline constexpr Piece kSetPieces[] = {
    {0x8266B70C, 0x10},  // the match's two TeamFile pointers, the form number (0x8266B714)
    {0x82509E50, 2 * kTeamFileBytes},  // a friendly's two TeamFiles
    {0x824F2120, 0x10},  // the team kicking off (0x824F2128), the team playing up (0x824F212C)
    {0x825433C0, 2},     // pitch number and type
    {0x8253B300, 8},     // substitutes: allowed, on the bench
    {0x82543330, 0x50},  // the competition's rules (friendly, extra time, penalties, cards)
    {0x82539C8C, 0x10},  // the pads' fire counters as the menus left them
};
inline constexpr Piece kSimPieces[] = {
    {0x824F11DE, 1},      // Rand: key
    {0x824F12FC, 2},      // Rand: index, seed
    {0x824F1D10, 4},      // the match's tick
    {0x824F1E60, 0x20},   // the clock, the advert boards
    {0x824F1F78, 0x17C},  // both teams' statistics and TeamGeneralInfo, stoppage timers, game state
    {0x82539C0C, 2},      // the frame counter
    {0x82539C4C, 0x10},   // the camera (16.16)
    {0x8253B4A0, 8},      // the goals
    // onScreen (+84) of every sprite the rig keeps: shadow, ball, both goals, 22 players,
    // numbers, mark, booked, referee, corner flag
    {0x824A75C0 + 84, 2}, {0x824A7550 + 84, 2}, {0x824A78D0 + 84, 2}, {0x824A7940 + 84, 2},
    {0x824A6BB0 + 0 * 112 + 84, 2}, {0x824A6BB0 + 1 * 112 + 84, 2}, {0x824A6BB0 + 2 * 112 + 84, 2},
    {0x824A6BB0 + 3 * 112 + 84, 2}, {0x824A6BB0 + 4 * 112 + 84, 2}, {0x824A6BB0 + 5 * 112 + 84, 2},
    {0x824A6BB0 + 6 * 112 + 84, 2}, {0x824A6BB0 + 7 * 112 + 84, 2}, {0x824A6BB0 + 8 * 112 + 84, 2},
    {0x824A6BB0 + 9 * 112 + 84, 2}, {0x824A6BB0 + 10 * 112 + 84, 2}, {0x824A6BB0 + 11 * 112 + 84, 2},
    {0x824A6BB0 + 12 * 112 + 84, 2}, {0x824A6BB0 + 13 * 112 + 84, 2}, {0x824A6BB0 + 14 * 112 + 84, 2},
    {0x824A6BB0 + 15 * 112 + 84, 2}, {0x824A6BB0 + 16 * 112 + 84, 2}, {0x824A6BB0 + 17 * 112 + 84, 2},
    {0x824A6BB0 + 18 * 112 + 84, 2}, {0x824A6BB0 + 19 * 112 + 84, 2}, {0x824A6BB0 + 20 * 112 + 84, 2},
    {0x824A6BB0 + 21 * 112 + 84, 2},
    {0x824A6A60 + 84, 2}, {0x824A6AD0 + 84, 2}, {0x824A6980 + 84, 2}, {0x824A6B40 + 84, 2},
    {0x824A5B88 + 84, 2}, {0x824A57A8 + 84, 2},
};

// The piece list's head: u16 version 1, u16 count, then u32 address and u32 length each.
inline void PutPieceList(std::vector<uint8_t>& out, const std::vector<Piece>& pieces);

constexpr uint32_t Fourcc(char a, char b, char c, char d) {
  return uint32_t(uint8_t(a)) << 24 | uint32_t(uint8_t(b)) << 16 | uint32_t(uint8_t(c)) << 8 | uint8_t(d);
}

inline uint16_t R16(const uint8_t* base, uint32_t a) { return uint16_t(base[a] << 8 | base[a + 1]); }
inline uint32_t R32(const uint8_t* base, uint32_t a) {
  return uint32_t(base[a]) << 24 | uint32_t(base[a + 1]) << 16 | uint32_t(base[a + 2]) << 8 | base[a + 3];
}
inline void W16(uint8_t* p, uint32_t v) { p[0] = uint8_t(v >> 8); p[1] = uint8_t(v); }
inline void W32(uint8_t* p, uint32_t v) {
  p[0] = uint8_t(v >> 24); p[1] = uint8_t(v >> 16); p[2] = uint8_t(v >> 8); p[3] = uint8_t(v);
}

struct Chapter {
  uint32_t frame;
  uint8_t kind, team;
  uint16_t value;
};

// XENT: the state as the match function is entered (sub_8216F090), before its own setup draws
// from it and derives from it (the form number, the kits and sprite banks, ...): Rand, the
// pieces of XSET, the two TeamGames the menu built for the match (0x8253A560 and 0x8253AC08,
// 0x6A8 apart; sub_82198020 picks the kits and sprite banks from them; 0x825438D8 is only the
// match's own copy of them, for the highlights) and the TeamFiles the match's two pointers
// show. Playback puts it back there and lets the game set the match up again.
inline constexpr Piece kEntryPieces[] = {{0x824F11DE, 1}, {0x824F12FC, 2}, {0x8253A560, 2 * 0x6A8}};
inline std::vector<Piece> g_entryPieces;
inline std::vector<uint8_t> g_entry;  // the pieces' bytes, taken by NoteMatchEntry
inline void NoteMatchEntry(const uint8_t* base) {
  g_entryPieces.assign(std::begin(kEntryPieces), std::end(kEntryPieces));
  g_entryPieces.insert(g_entryPieces.end(), std::begin(kSetPieces), std::end(kSetPieces));
  for (int t = 0; t < 2; ++t) {
    const uint32_t a = R32(base, kMatchTeams + 4 * t);
    if (a >= 0x82490000 && a < 0x826E4B4C - kTeamFileBytes) g_entryPieces.push_back({a, kTeamFileBytes});
  }
  g_entry.clear();
  for (const Piece& p : g_entryPieces) g_entry.insert(g_entry.end(), base + p.addr, base + p.addr + p.len);
}

struct Recording {
  bool on = false;
  bool frameOpen = false;  // a match-loop iteration started and its sprites are not taken yet
  std::vector<uint8_t> meta, frms, pads;
  std::vector<uint8_t> set, sim;            // XSET's pieces' bytes, XSIM's per iteration
  std::vector<Piece> setPieces;             // XSET's list (the TeamFiles' are found at the start)
  uint8_t pendingPad[2 * kPadBytes] = {};   // taken at the top of the iteration open now
  std::vector<uint8_t> pendingSim;
  uint32_t noSpritePass = 0;                // iterations that ended without a sprite pass
  std::vector<uint8_t> reads;               // XRDS: the pad reads, run-length (NoteRead)
  uint8_t readPads[2 * kPadBytes] = {};     // the cycle being read (users 0, 1)
  uint8_t readOk = 0;                       // bit per user: the read succeeded
  size_t lastRun = SIZE_MAX;                // offset of the last run in `reads`
  std::vector<uint32_t> offsets;
  std::vector<Chapter> chapters;
  uint16_t lastHalf = 0xFFFF;
};

inline Recording g_rec;

// replays\xrp.log: one line per match (started, frames, where it was written or why not).
inline std::string ReplayDir();
inline void Log(const char* fmt, ...) {
  static FILE* f = std::fopen((ReplayDir() + "\\xrp.log").c_str(), "a");
  if (!f) return;
  va_list ap;
  va_start(ap, fmt);
  std::vfprintf(f, fmt, ap);
  va_end(ap);
  std::fputc('\n', f);
  std::fflush(f);
}

// ---- recording --------------------------------------------------------------------------------

// META: the teams, competition and pitch as the match was set up, taken with the first frame
// (the match function sets parts of it up itself before its loop).
inline void BuildMeta(const uint8_t* base) {
  Recording& r = g_rec;
  r.meta.assign(kMetaBytes, 0);
  uint8_t* q = r.meta.data();
  W16(q, 1);                      q += 2;  // meta version
  W16(q, 320);                    q += 2;  // screen width
  W16(q, 16 | 32 | 256);          q += 2;  // the view is recorded; the XBLA style
  W16(q, 256);                    q += 2;  // the view height the match is simulated in
  W32(q, uint32_t(std::time(nullptr))); q += 4;
  std::snprintf(reinterpret_cast<char*>(q), 32, "%s", "SWOS XBLA port"); q += 32;
  q += 4;                                  // the final score, at the end
  W16(q, R16(base, kPitch));      q += 2;
  W16(q, R16(base, kMaxSubstitutes)); q += 2;
  W16(q, 0);                      q += 2;
  std::memcpy(q, base + kGameName, 40);  q += 40;
  std::memcpy(q, base + kGameRound, 40); q += 40;
  std::memcpy(q, base + kTopTeamGame, kTeamBytes); q += kTeamBytes;  // big-endian already
  std::memcpy(q, base + kBottomTeamGame, kTeamBytes);
}

// The top of an iteration of the match loop (0x8216F800). The first one with no recording
// running starts one: the match function can play several matches in one call (it loops
// back after the result screen), so its entry is not where a match starts.
inline void FrameOpen(const uint8_t* base) {
  Recording& r = g_rec;
  if (!r.on) {
    r = Recording{};
    r.on = true;
    Log("match start");
    // XSET: the setup, as the first iteration starts (the replay rig's record 0)
    r.setPieces.assign(std::begin(kSetPieces), std::end(kSetPieces));
    for (int i = 0; i < 2; ++i) {
      const uint32_t t = R32(base, kMatchTeams + 4 * i);
      if (t >= 0x82490000 && t < 0x826E4B4C - kTeamFileBytes) r.setPieces.push_back({t, kTeamFileBytes});
    }
    for (const Piece& p : r.setPieces) r.set.insert(r.set.end(), base + p.addr, base + p.addr + p.len);
  }
  if (r.frameOpen) ++r.noSpritePass;  // the last one drew nothing: its state is replaced
  r.frameOpen = true;
  // XSIM and XPAD: the state and the pads as this iteration starts
  r.pendingSim.clear();
  for (const Piece& p : kSimPieces) r.pendingSim.insert(r.pendingSim.end(), base + p.addr, base + p.addr + p.len);
  std::memcpy(r.pendingPad, swosrec::g_pad, sizeof r.pendingPad);
}

// SWOS United's Sprite_WalkedOff: a player who reached his exit point while the teams leave.
inline bool WalkedOff(const uint8_t* base, uint32_t s) {
  const uint16_t st = R16(base, kGameState);
  if (st != 23 && st != 24 && st != 25 && st != 26) return false;
  const int16_t z = int16_t(R16(base, s + kSprZ)), destX = int16_t(R16(base, s + kSprDestX));
  if (z >= kHudZ || destX <= 590) return false;
  const int dx = int16_t(R16(base, s + kSprX)) - destX;
  const int dy = int16_t(R16(base, s + kSprY)) - int16_t(R16(base, s + kSprDestY));
  return dx >= -12 && dx <= 12 && dy >= -12 && dy <= 12;
}

inline void AddChapter(uint8_t kind, uint8_t team, uint16_t value) {
  g_rec.chapters.push_back({uint32_t(g_rec.offsets.size()), kind, team, value});
}

// After the sprite pass (sub_82197A68): one frame, if a match-loop iteration is open.
inline void CaptureFrame(const uint8_t* base) {
  Recording& r = g_rec;
  if (!r.on || !r.frameOpen) return;
  r.frameOpen = false;
  if (r.offsets.empty()) BuildMeta(base);

  const uint32_t start = uint32_t(r.frms.size());
  r.frms.resize(start + kFrameHead + kMaxSprites * kSpriteBytes);
  uint8_t* h = r.frms.data() + start;
  W32(h + 2, uint32_t(R16(base, kCameraX)) << 16);
  W32(h + 6, uint32_t(R16(base, kCameraY)) << 16);
  W16(h + 10, R16(base, kTeam1Goals));
  W16(h + 12, R16(base, kTeam2Goals));
  W16(h + 14, R16(base, kCrowdState));
  W16(h + 16, base[kClockHundreds] * 100 + base[kClockTens] * 10 + base[kClockUnits]);
  W16(h + 18, uint16_t(R16(base, kAdvertLine) + 1));

  uint32_t count = 0;
  const uint32_t table = R32(base, kGraphicsTable);
  int n = R16(base, kNumSprites);
  if (n > kMaxSprites) n = kMaxSprites;
  for (int i = 0; i < n; ++i) {
    const uint32_t s = R32(base, kSortedSprites + 4 * i);
    if (!s) continue;
    const int16_t dosImage = int16_t(R16(base, s + kSprImage));
    const int16_t z = int16_t(R16(base, s + kSprZ));
    if (dosImage < 0 || z >= kHudZ) continue;
    const int image = dosImage - kDosToAmiga;
    if (image < 0 || !table) continue;
    const uint32_t g = R32(base, table + 4 * dosImage);
    if (!g || WalkedOff(base, s)) continue;
    uint8_t* p = h + kFrameHead + count * kSpriteBytes;
    W16(p, uint16_t(image));
    W16(p + 2, uint16_t(int16_t(R16(base, s + kSprX)) - int16_t(R16(base, g + kGfxCentreX))));
    W16(p + 4, uint16_t(int16_t(R16(base, s + kSprY)) - int16_t(R16(base, g + kGfxCentreY)) - z));
    ++count;
  }
  W16(h, count);
  r.frms.resize(start + kFrameHead + count * kSpriteBytes);

  // Chapters: each half's start, every goal (as SWOS United's ReplayRec_FrameEnd).
  const uint16_t half = R16(base, kHalfNumber);
  if (r.offsets.empty() || half != r.lastHalf) {
    AddChapter(2, 0, half);
    r.lastHalf = half;
  }
  if (!r.offsets.empty()) {
    const uint8_t* prev = r.frms.data() + r.offsets.back();
    h = r.frms.data() + start;
    if (R16(h, 10) > R16(prev, 10)) AddChapter(1, 1, R16(h, 10));
    if (R16(h, 12) > R16(prev, 12)) AddChapter(1, 2, R16(h, 12));
  }

  r.pads.insert(r.pads.end(), r.pendingPad, r.pendingPad + sizeof r.pendingPad);
  r.sim.insert(r.sim.end(), r.pendingSim.begin(), r.pendingSim.end());
  r.offsets.push_back(start);
}

// Every pad read of the game (sub_82214150, users 0..3 in turn), as the game was given it. The
// match reads once per iteration, inside its work; other loops (the frames before the kick-off,
// a replay, the statistics) read on their own. XRDS keeps them all, run-length: a run is u32 the
// iteration (frames committed so far: an iteration's own read carries its number, a read after
// its sprite pass the next one's), u8 flags (1: inside the iteration's work, 2/4: user 0/1's
// read succeeded), u16 how many reads in a row, then 2 x 12 bytes XINPUT_GAMEPAD of users 0, 1.
constexpr uint32_t kReadRunBytes = 4 + 1 + 2 + 2 * kPadBytes;
inline void NoteRead(uint32_t user, bool ok, const uint8_t* gamepad) {
  Recording& r = g_rec;
  if (!r.on || user > 1) return;
  if (ok) std::memcpy(r.readPads + user * kPadBytes, gamepad, kPadBytes);
  else std::memset(r.readPads + user * kPadBytes, 0, kPadBytes);
  r.readOk = uint8_t((r.readOk & ~(1u << user)) | (ok ? 1u << user : 0u));
  if (user != 1) return;  // a cycle is complete with user 1's read
  const uint32_t it = uint32_t(r.offsets.size());
  const uint8_t flags = uint8_t((r.frameOpen ? 1 : 0) | r.readOk << 1);
  if (r.lastRun != SIZE_MAX) {
    uint8_t* last = r.reads.data() + r.lastRun;
    if (R32(last, 0) == it && last[4] == flags && R16(last, 5) < 0xFFFF &&
        std::memcmp(last + 7, r.readPads, 2 * kPadBytes) == 0) {
      W16(last + 5, R16(last, 5) + 1);
      return;
    }
  }
  r.lastRun = r.reads.size();
  r.reads.resize(r.lastRun + kReadRunBytes);
  uint8_t* q = r.reads.data() + r.lastRun;
  W32(q, it);
  q[4] = flags;
  W16(q + 5, 1);
  std::memcpy(q + 7, r.readPads, 2 * kPadBytes);
}

// ---- writing ----------------------------------------------------------------------------------

inline void PutPieceList(std::vector<uint8_t>& out, const std::vector<Piece>& pieces) {
  const size_t at = out.size();
  out.resize(at + 4 + 8 * pieces.size());
  W16(out.data() + at, 1);
  W16(out.data() + at + 2, uint16_t(pieces.size()));
  for (size_t i = 0; i < pieces.size(); ++i) {
    W32(out.data() + at + 4 + 8 * i, pieces[i].addr);
    W32(out.data() + at + 8 + 8 * i, pieces[i].len);
  }
}

struct Chunk {
  uint32_t fourcc;
  std::vector<uint8_t> data;
  uint32_t raw;
};

// Raw deflate when it saves anything (as srp_writer.c's chunk_make), else stored.
inline Chunk MakeChunk(uint32_t fourcc, std::vector<uint8_t> raw, bool compress) {
  Chunk c{fourcc, std::move(raw), 0};
  c.raw = uint32_t(c.data.size());
  if (compress && c.raw > 256) {
    std::vector<uint8_t> packed(mz_compressBound(c.raw));
    const size_t n = tdefl_compress_mem_to_mem(
        packed.data(), packed.size(), c.data.data(), c.raw,
        tdefl_create_comp_flags_from_zip_params(MZ_BEST_COMPRESSION, -MZ_DEFAULT_WINDOW_BITS, MZ_DEFAULT_STRATEGY));
    if (n > 0 && n < c.raw) {
      packed.resize(n);
      c.data = std::move(packed);
    }
  }
  return c;
}

inline std::vector<uint8_t> BuildFile(const Recording& r) {
  const uint32_t frames = uint32_t(r.offsets.size());
  std::vector<uint8_t> seek(8 + ((frames + kSeekInterval - 1) / kSeekInterval) * 12);
  W16(seek.data(), kSeekInterval);
  W32(seek.data() + 4, (frames + kSeekInterval - 1) / kSeekInterval);
  for (uint32_t i = 0, f = 0; f < frames; ++i, f += kSeekInterval) {
    uint8_t* p = seek.data() + 8 + i * 12;
    W32(p, f);
    W32(p + 4, r.offsets[f]);
    W32(p + 8, 0);  // no sounds yet
  }
  std::vector<uint8_t> chap(4 + r.chapters.size() * 8);
  W32(chap.data(), uint32_t(r.chapters.size()));
  for (size_t i = 0; i < r.chapters.size(); ++i) {
    uint8_t* p = chap.data() + 4 + i * 8;
    W32(p, r.chapters[i].frame);
    p[4] = r.chapters[i].kind;
    p[5] = r.chapters[i].team;
    W16(p + 6, r.chapters[i].value);
  }

  std::vector<Chunk> chunks;
  chunks.push_back(MakeChunk(Fourcc('M', 'E', 'T', 'A'), r.meta, false));
  chunks.push_back(MakeChunk(Fourcc('F', 'R', 'M', 'S'), r.frms, true));
  chunks.push_back(MakeChunk(Fourcc('S', 'E', 'E', 'K'), std::move(seek), false));
  chunks.push_back(MakeChunk(Fourcc('C', 'H', 'A', 'P'), std::move(chap), false));
  chunks.push_back(MakeChunk(Fourcc('X', 'P', 'A', 'D'), r.pads, true));
  std::vector<uint8_t> xset;
  PutPieceList(xset, r.setPieces);
  xset.insert(xset.end(), r.set.begin(), r.set.end());
  chunks.push_back(MakeChunk(Fourcc('X', 'S', 'E', 'T'), std::move(xset), true));
  if (!g_entry.empty()) {
    std::vector<uint8_t> xent;
    PutPieceList(xent, g_entryPieces);
    xent.insert(xent.end(), g_entry.begin(), g_entry.end());
    chunks.push_back(MakeChunk(Fourcc('X', 'E', 'N', 'T'), std::move(xent), true));
  }
  std::vector<uint8_t> xrds(4);
  W32(xrds.data(), uint32_t(r.reads.size() / kReadRunBytes));
  xrds.insert(xrds.end(), r.reads.begin(), r.reads.end());
  chunks.push_back(MakeChunk(Fourcc('X', 'R', 'D', 'S'), std::move(xrds), true));
  std::vector<uint8_t> xsim;
  PutPieceList(xsim, std::vector<Piece>(std::begin(kSimPieces), std::end(kSimPieces)));
  xsim.insert(xsim.end(), r.sim.begin(), r.sim.end());
  chunks.push_back(MakeChunk(Fourcc('X', 'S', 'I', 'M'), std::move(xsim), true));

  constexpr uint32_t kHeader = 32, kDir = 16;
  size_t total = kHeader + chunks.size() * kDir;
  for (const Chunk& c : chunks) total += c.data.size();
  std::vector<uint8_t> file(total, 0);
  uint8_t* f = file.data();
  std::memcpy(f, "SWXR", 4);
  W16(f + 4, 1);          // version
  W16(f + 6, 2 | 4);      // seek, chapters (no audio yet)
  W16(f + 8, kTickRate);
  W16(f + 10, 0);         // quirks
  W16(f + 12, 0x2A0);
  W16(f + 14, 0x370);
  W32(f + 16, frames);
  W16(f + 20, uint16_t(chunks.size()));
  uint32_t off = uint32_t(kHeader + chunks.size() * kDir);
  for (size_t i = 0; i < chunks.size(); ++i) {
    uint8_t* d = f + kHeader + i * kDir;
    W32(d, chunks[i].fourcc);
    W32(d + 4, off);
    W32(d + 8, uint32_t(chunks[i].data.size()));
    W32(d + 12, chunks[i].raw);
    std::memcpy(f + off, chunks[i].data.data(), chunks[i].data.size());
    off += uint32_t(chunks[i].data.size());
  }
  W32(f + 24, uint32_t(mz_crc32(MZ_CRC32_INIT, f + kHeader, total - kHeader)));
  return file;
}

// replays\ next to the executable
inline std::string ReplayDir() {  // Documents\SWOSX\replays (src/swos_paths.h)
  std::error_code ec;
  std::filesystem::create_directories(swospaths::ReplayDir(), ec);
  return swospaths::ReplayDir().string();
}

inline bool WriteXrp(const std::string& path, const std::vector<uint8_t>& data) {
  const std::string tmp = path + ".tmp";
  FILE* f = std::fopen(tmp.c_str(), "wb");
  if (!f) return false;
  const bool ok = std::fwrite(data.data(), 1, data.size(), f) == data.size();
  if (std::fclose(f) != 0 || !ok) {
    std::remove(tmp.c_str());
    return false;
  }
  return MoveFileExA(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}

// The match is over: the result screen (sub_820B6FA8) is about to show, which every way out of
// the match loop passes, a quit from the pause menu too. Patch in the final score and write.
inline void MatchEnd(const uint8_t* base, bool playback = false) {
  Recording& r = g_rec;
  if (!r.on) return;
  r.on = false;
  r.frameOpen = false;
  Log("match end: %u frames (%u iterations without a sprite pass)", uint32_t(r.offsets.size()), r.noSpritePass);
  if (r.offsets.empty()) return;
  W16(r.meta.data() + kMetaScoreOff, R16(base, kTeam1Goals));
  W16(r.meta.data() + kMetaScoreOff + 2, R16(base, kTeam2Goals));
  const std::vector<uint8_t> file = BuildFile(r);
  g_entry.clear();  // XENT belongs to the match after the function's entry only
  const std::string dir = ReplayDir();
  if (playback) {  // a recording played again (swos_xrp_play.h): only to compare with it
    const bool ok = WriteXrp(dir + "\\PLAYBACK.XRP", file);
    Log("wrote PLAYBACK.XRP (%u bytes): %s", uint32_t(file.size()), ok ? "ok" : "FAILED");
    r = Recording{};
    return;
  }
  const bool ok = WriteXrp(dir + "\\LATEST.XRP", file);
  Log("wrote LATEST.XRP (%u bytes): %s", uint32_t(file.size()), ok ? "ok" : "FAILED");
  if (swosset::Get().auto_save.Get()) {  // a dated copy, so the next match does not replace it
    char name[32];
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
    localtime_s(&tm, &t);
    std::strftime(name, sizeof name, "%Y%m%d-%H%M%S.XRP", &tm);
    const bool ok2 = WriteXrp(dir + "\\" + name, file);
    Log("wrote %s: %s", name, ok2 ? "ok" : "FAILED");
  }
  r = Recording{};
}

}  // namespace swosxrp
