// swos_xrp_play.h - play an .XRP of this port again with the game's own code (docs/XRP_FORMAT.md).
//
// SWOS_PLAY_XRP=<file> arms it. The next match the game starts (any friendly: its teams are
// replaced) becomes the recorded one: at the match function's entry (sub_8216F090) the setup
// of XSET goes in and Rand is set to where the recorded match had it before its first draw;
// from then on every pad read of users 0 and 1 is answered from XRDS, the recorded reads, in
// their order. Each iteration's state (XSIM) and picture (FRMS) are compared with the
// recording; replays\xrp.log gets the first frame that differs, or that none did. The match
// is recorded as usual, to replays\PLAYBACK.XRP. F10 hands the pads back (the comparison stops).
#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "swos_xrp.h"

namespace swosxrpplay {

using swosxrp::R16;
using swosxrp::R32;

struct Run {
  uint32_t count;
  uint8_t flags;
  uint8_t pads[24];
};

struct Play {
  bool loaded = false, active = false, done = false;
  std::string path;
  std::vector<uint8_t> frms, xset, xsim, xrds, meta, xent;
  std::vector<uint32_t> frameOff;  // FRMS offset of each frame
  std::vector<std::pair<uint32_t, uint32_t>> simPieces;
  uint32_t simHead = 0, simSize = 0, simCount = 0;
  // the reads, by (iteration, inside its work) in their order
  std::map<std::pair<uint32_t, int>, std::vector<Run>> reads;
  std::pair<uint32_t, int> curKey{0xFFFFFFFF, -1};
  size_t curRun = 0;
  uint32_t curUsed = 0;
  uint8_t given[24] = {};
  uint8_t givenOk = 0;
  uint32_t packet = 0;
  int64_t firstFrameDiff = -1, firstSimDiff = -1;
  uint32_t simDiffAddr = 0;
  uint32_t frames = 0;
};

inline Play g_play;

inline bool Inflate(const uint8_t* src, uint32_t stored, uint32_t raw, std::vector<uint8_t>& out) {
  if (stored == raw) {
    out.assign(src, src + stored);
    return true;
  }
  size_t n = 0;
  void* p = tinfl_decompress_mem_to_heap(src, stored, &n, 0);  // raw deflate
  if (!p) return false;
  out.assign(static_cast<uint8_t*>(p), static_cast<uint8_t*>(p) + n);
  mz_free(p);
  return n == raw;
}

inline bool Load(Play& p, const char* path) {
  FILE* f = std::fopen(path, "rb");
  if (!f) return false;
  std::vector<uint8_t> d;
  uint8_t buf[65536];
  size_t n;
  while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) d.insert(d.end(), buf, buf + n);
  std::fclose(f);
  if (d.size() < 32 || std::memcmp(d.data(), "SWXR", 4) != 0) return false;
  const uint32_t count = R16(d.data(), 20);
  std::map<std::string, std::vector<uint8_t>> c;
  for (uint32_t i = 0; i < count; ++i) {
    const uint8_t* e = d.data() + 32 + 16 * i;
    const uint32_t off = R32(e, 4), stored = R32(e, 8), raw = R32(e, 12);
    if (off + stored > d.size()) return false;
    std::vector<uint8_t> body;
    if (!Inflate(d.data() + off, stored, raw, body)) return false;
    c[std::string(reinterpret_cast<const char*>(e), 4)] = std::move(body);
  }
  for (const char* need : {"FRMS", "XSET", "XSIM", "XRDS", "META"})
    if (!c.count(need)) {
      swosxrp::Log("playback: %s has no %s (recorded before it was written)", path, need);
      return false;
    }
  p.frms = std::move(c["FRMS"]);
  p.xset = std::move(c["XSET"]);
  p.xsim = std::move(c["XSIM"]);
  p.xrds = std::move(c["XRDS"]);
  p.meta = std::move(c["META"]);
  if (c.count("XENT")) p.xent = std::move(c["XENT"]);
  for (uint32_t o = 0; o + 20 <= p.frms.size(); o += 20 + 6 * R16(p.frms.data(), o)) p.frameOff.push_back(o);
  const uint32_t pc = R16(p.xsim.data(), 2);
  p.simHead = 4 + 8 * pc;
  for (uint32_t i = 0; i < pc; ++i) {
    p.simPieces.push_back({R32(p.xsim.data(), 4 + 8 * i), R32(p.xsim.data(), 8 + 8 * i)});
    p.simSize += p.simPieces.back().second;
  }
  p.simCount = p.simSize ? uint32_t((p.xsim.size() - p.simHead) / p.simSize) : 0;
  const uint32_t runs = R32(p.xrds.data(), 0);
  for (uint32_t i = 0; i < runs; ++i) {
    const uint8_t* q = p.xrds.data() + 4 + i * swosxrp::kReadRunBytes;
    Run r;
    r.count = R16(q, 5);
    r.flags = q[4];
    std::memcpy(r.pads, q + 7, 24);
    p.reads[{R32(q, 0), q[4] & 1}].push_back(r);
  }
  p.path = path;
  p.loaded = true;
  swosxrp::Log("playback: loaded %s, %u frames, %u read runs", path, uint32_t(p.frameOff.size()), runs);
  return true;
}

// SWOS_PLAY_XRP, read once.
inline bool Armed() {
  static bool tried = false;
  if (!tried) {
    tried = true;
    if (const char* path = std::getenv("SWOS_PLAY_XRP"))
      if (!Load(g_play, path)) swosxrp::Log("playback: could not load %s", path);
  }
  return g_play.loaded && !g_play.done;
}

inline bool Active() { return g_play.active; }

// Rand before the recorded match's first draw (as SWOS United's scripts/xgd_convert.py works it
// out): Rand is a table read at a counter xored with a key; the counter of the first record lies
// below the first number drawn (the players' form number), one draw earlier still (the chance of
// a card comes first).
inline bool RandBefore(const uint8_t* base, uint8_t key, uint8_t first, uint8_t index, uint8_t form,
                       uint8_t& seed, uint8_t& xorIndex, uint8_t& xorKey) {
  const uint32_t table = R32(base, 0x824AA57C);
  if (!table) return false;
  for (int back = 1; back < 256; ++back) {
    const uint8_t c = uint8_t(first - back);
    uint8_t k, i;
    if (c < first || first == 0) {
      k = key;
      i = index;
    } else {
      i = uint8_t(index - 1);
      k = i ? base[table + i] : 0;
    }
    if (uint8_t(base[table + c] ^ k) == form) {
      seed = uint8_t(c - 1);
      xorIndex = i;
      xorKey = k;
      return true;
    }
  }
  return false;
}

// Puts a piece list's bytes back (XENT, XSET). The TeamFiles (the pieces of kTeamFileBytes after
// the first `fixed`) go to the TeamFiles this match's pointers show; at kMatchTeams only what
// follows the pointers is taken, unless `pointersToo`.
inline void PutPieces(uint8_t* base, const std::vector<uint8_t>& list, uint32_t fixed) {
  const uint32_t n = R16(list.data(), 2);
  uint32_t o = 4 + 8 * n, teams = 0;
  for (uint32_t i = 0; i < n; ++i) {
    const uint32_t addr = R32(list.data(), 4 + 8 * i), len = R32(list.data(), 8 + 8 * i);
    uint32_t to = addr;
    if (i >= fixed && len == swosxrp::kTeamFileBytes && teams < 2) {
      to = R32(base, swosxrp::kMatchTeams + 4 * teams++);
      if (to < 0x82490000 || to >= 0x826E4B4C - swosxrp::kTeamFileBytes) to = addr;
    }
    if (addr == swosxrp::kMatchTeams)
      std::memcpy(base + addr + 8, list.data() + o + 8, len - 8);
    else
      std::memcpy(base + to, list.data() + o, len);
    o += len;
  }
}

// The match function is entered: the recorded match's starting state goes in.
inline void OnMatchEntry(uint8_t* base) {
  Play& p = g_play;
  if (!Armed() || p.active) return;
  const uint32_t fixedEntry = uint32_t(std::size(swosxrp::kEntryPieces) + std::size(swosxrp::kSetPieces));
  if (!p.xent.empty() && R16(p.xent.data(), 2) >= fixedEntry) {
    // XENT: the state as the recorded match function was entered; the game sets it up itself
    PutPieces(base, p.xent, fixedEntry);
    swosxrp::Log("playback: the state as the recorded match was entered (Rand counter %u index %u key %u)",
                 base[0x824F12FD], base[0x824F12FC], base[0x824F11DE]);
  } else {
    // (older recordings) XSET, the state at the first iteration, and Rand worked out from XSIM's
    // first record and the form number
    PutPieces(base, p.xset, uint32_t(std::size(swosxrp::kSetPieces)));
    auto simByte = [&](uint32_t addr) -> uint8_t {
      uint32_t off = p.simHead;
      for (auto& pc : p.simPieces) {
        if (addr >= pc.first && addr < pc.first + pc.second) return p.xsim[off + addr - pc.first];
        off += pc.second;
      }
      return 0;
    };
    uint8_t seed, xi, xk;
    const uint32_t n = R16(p.xset.data(), 2);
    const uint8_t form = uint8_t(R16(p.xset.data(), 4 + 8 * n + 8));  // 0x8266B714, low byte
    if (RandBefore(base, simByte(0x824F11DE), simByte(0x824F12FD), simByte(0x824F12FC), form, seed, xi, xk)) {
      base[0x824F12FD] = seed;
      base[0x824F12FC] = xi;
      base[0x824F11DE] = xk;
      swosxrp::Log("playback: Rand before the kick-off (worked out): counter %u index %u key %u", seed, xi, xk);
    } else {
      swosxrp::Log("playback: Rand before the kick-off not found");
    }
  }
  p.active = true;
  p.frames = 0;
  swosxrp::Log("playback: started %s", p.path.c_str());
}

// A pad read of `user` (0..3) is being answered: the recorded one instead, for users 0 and 1.
// Returns true when it replaced the answer (result in *ok, the 12 bytes in gamepad).
inline bool AnswerRead(uint32_t user, bool& ok, uint8_t* gamepad, uint32_t& packet) {
  Play& p = g_play;
  if (!p.active || user > 1) return false;
  if (user == 0) {  // a new read cycle: the next recorded one
    const std::pair<uint32_t, int> key{uint32_t(swosxrp::g_rec.offsets.size()), swosxrp::g_rec.frameOpen ? 1 : 0};
    if (key != p.curKey) {
      p.curKey = key;
      p.curRun = 0;
      p.curUsed = 0;
    }
    auto it = p.reads.find(key);
    if (it != p.reads.end() && p.curRun < it->second.size()) {
      const Run& r = it->second[p.curRun];
      if (std::memcmp(p.given, r.pads, 24) != 0 || p.givenOk != ((r.flags >> 1) & 3)) ++p.packet;
      std::memcpy(p.given, r.pads, 24);
      p.givenOk = (r.flags >> 1) & 3;
      if (++p.curUsed >= r.count) {
        ++p.curRun;
        p.curUsed = 0;
      }
    }  // (none recorded here, or more reads than recorded: the last answer again)
  }
  ok = (p.givenOk >> user) & 1;
  std::memcpy(gamepad, p.given + 12 * user, 12);
  packet = p.packet;
  return true;
}

// The top of an iteration, after swosxrp::FrameOpen took its XSIM record: compare it.
inline void CheckSim() {
  Play& p = g_play;
  if (!p.active || p.firstSimDiff >= 0) return;
  const swosxrp::Recording& r = swosxrp::g_rec;
  const uint32_t j = uint32_t(r.offsets.size());
  if (j >= p.simCount || r.pendingSim.size() != p.simSize) return;
  const uint8_t* rec = p.xsim.data() + p.simHead + size_t(j) * p.simSize;
  if (std::memcmp(rec, r.pendingSim.data(), p.simSize) == 0) return;
  uint32_t off = 0;
  for (auto& pc : p.simPieces) {
    for (uint32_t b = 0; b < pc.second; ++b)
      if (rec[off + b] != r.pendingSim[off + b]) {
        p.firstSimDiff = j;
        p.simDiffAddr = pc.first + b;
        swosxrp::Log("playback: state differs at iteration %u, 0x%08X: recorded %02X, now %02X", j,
                     p.simDiffAddr, rec[off + b], r.pendingSim[off + b]);
        return;
      }
    off += pc.second;
  }
}

// A frame was taken (swosxrp::CaptureFrame): compare it with the recorded one.
inline void CheckFrame() {
  Play& p = g_play;
  if (!p.active) return;
  const swosxrp::Recording& r = swosxrp::g_rec;
  if (r.offsets.empty()) return;
  const uint32_t j = uint32_t(r.offsets.size() - 1);
  p.frames = j + 1;
  if (p.firstFrameDiff >= 0 || j >= p.frameOff.size()) return;
  const uint32_t a = r.offsets[j], b = uint32_t(r.frms.size());
  const uint32_t ra = p.frameOff[j], rb = j + 1 < p.frameOff.size() ? p.frameOff[j + 1] : uint32_t(p.frms.size());
  if (b - a == rb - ra && std::memcmp(r.frms.data() + a, p.frms.data() + ra, b - a) == 0) return;
  p.firstFrameDiff = j;
  swosxrp::Log("playback: picture differs at frame %u (%u sprites recorded, %u now)", j, R16(p.frms.data(), ra),
               R16(r.frms.data(), a));
}

// F10: the pads back to the player.
inline void Stop(const char* why) {
  Play& p = g_play;
  if (!p.active) return;
  p.active = false;
  p.done = true;
  swosxrp::Log("playback: stopped (%s) after %u frames of %u; first state difference %lld, first picture "
               "difference %lld (-1: none)",
               why, p.frames, uint32_t(p.frameOff.size()), static_cast<long long>(p.firstSimDiff),
               static_cast<long long>(p.firstFrameDiff));
}

}  // namespace swosxrpplay
