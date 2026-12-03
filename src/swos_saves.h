// swos_saves.h - the game's saves as one file each in Documents\SWOSX\save (src/swos_paths.h).
//
// The game keeps every save in one file of its own format, user.dat in its save package
// (HIL_FORMAT_XBLA.md): entries of a 96-byte head (magic 0xAD015474, version 2, type, data
// offset, size, room, checksum, name at +28, flags at +0x5C), the data, its checksum again.
// Its save class (vtable 0x82016080) opens the package and the file for every use and closes
// both after (open sub_8215D4F0, mode 0 read / 1, 2 change; close sub_8215CAB8), so between
// two uses the file is free:
//   - before an open, when save\ is not as this port last left it, user.dat is made again from
//     save\ (the entries it has keep their place and flags, new files come after them);
//   - after a use that may have changed it (mode 1 or 2), user.dat is taken apart into save\:
//     changed entries written, entries the game removed deleted.
// The very first time (no profile\saves.sig yet) user.dat is taken apart instead, so the saves
// made before come along. Names are the file names; the type is the extension (OPTIONS.OPT has
// the type ".IPT"). The game's .HIL is its own format, not SWOS United's.
#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <system_error>
#include <vector>

#include "swos_paths.h"

namespace swossaves {

namespace fs = std::filesystem;

constexpr uint32_t kMagic = 0xAD015474;
constexpr uint32_t kHead = 96;

inline uint32_t Be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
inline void PutBe32(uint8_t* p, uint32_t v) {
  p[0] = uint8_t(v >> 24);
  p[1] = uint8_t(v >> 16);
  p[2] = uint8_t(v >> 8);
  p[3] = uint8_t(v);
}

struct Entry {
  std::string name;
  uint32_t type = 0;
  uint8_t flags = 0xFF;
  std::vector<uint8_t> data;
};

inline void Log(const char* fmt, const std::string& a = {}, const std::string& b = {}) {
  std::error_code ec;
  fs::create_directories(swospaths::LogDir(), ec);
  if (FILE* f = _wfopen((swospaths::LogDir() / L"saves.log").c_str(), L"a")) {
    std::fprintf(f, fmt, a.c_str(), b.c_str());
    std::fputc('\n', f);
    std::fclose(f);
  }
}

inline bool ReadFile(const fs::path& p, std::vector<uint8_t>& out) {
  std::ifstream f(p, std::ios::binary);
  if (!f) return false;
  out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
  return true;
}

inline bool WriteFile(const fs::path& p, const std::vector<uint8_t>& d) {
  const fs::path tmp = p.wstring() + L".tmp";
  {
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f.write(reinterpret_cast<const char*>(d.data()), std::streamsize(d.size()));
    if (!f) return false;
  }
  std::error_code ec;
  fs::rename(tmp, p, ec);
  return !ec;
}

inline uint32_t Checksum(const std::vector<uint8_t>& d) {
  uint32_t s = 0;
  for (uint8_t b : d) s += uint32_t(int32_t(int8_t(b)));
  return s;
}

inline std::string Upper(std::string s) {
  for (char& c : s) c = char(std::toupper(uint8_t(c)));
  return s;
}

// the type of a file name: its extension, 4 characters with the dot
inline bool TypeOf(const std::string& name, uint32_t& type) {
  const std::string n = Upper(name);
  if (n == "OPTIONS.OPT") {
    type = 0x2E495054;  // ".IPT"
    return true;
  }
  static const char* const kTypes[] = {".HIL", ".CAR", ".SEA", ".PRE", ".DIY", ".TAC"};
  const size_t dot = n.rfind('.');
  if (dot == std::string::npos) return false;
  for (const char* t : kTypes)
    if (n.compare(dot, std::string::npos, t) == 0) {
      type = Be32(reinterpret_cast<const uint8_t*>(t));
      return true;
    }
  return false;
}

inline bool Parse(const std::vector<uint8_t>& d, std::vector<Entry>& out) {
  out.clear();
  uint64_t o = 0;
  while (o + kHead <= d.size()) {
    const uint8_t* h = d.data() + o;
    if (Be32(h) != kMagic) break;
    const uint32_t off = Be32(h + 12), size = Be32(h + 16), room = Be32(h + 20);
    if (off < o + kHead || uint64_t(off) + size > d.size() || room < size) return false;
    Entry e;
    e.type = Be32(h + 8);
    const char* nm = reinterpret_cast<const char*>(h + 28);
    e.name.assign(nm, strnlen(nm, 64));
    e.flags = h[0x5C];
    e.data.assign(d.begin() + off, d.begin() + off + size);
    if (e.type != 0 && size > 0) out.push_back(std::move(e));  // (a removed entry keeps its room, type 0)
    o = uint64_t(off) + room;
  }
  return true;
}

inline std::vector<uint8_t> Build(const std::vector<Entry>& entries) {
  std::vector<uint8_t> d;
  for (const Entry& e : entries) {
    const uint32_t at = uint32_t(d.size());
    const uint32_t size = uint32_t(e.data.size());
    const uint32_t room = (size + 4 + 0xFFF) & ~0xFFFu;
    d.resize(at + kHead + room, 0);
    uint8_t* h = d.data() + at;
    PutBe32(h, kMagic);
    PutBe32(h + 4, 2);
    PutBe32(h + 8, e.type);
    PutBe32(h + 12, at + kHead);
    PutBe32(h + 16, size);
    PutBe32(h + 20, room);
    const uint32_t sum = Checksum(e.data);
    PutBe32(h + 24, sum);
    std::memcpy(h + 28, e.name.data(), std::min<size_t>(e.name.size(), 63));
    h[0x5C] = e.flags;
    std::memcpy(h + kHead, e.data.data(), size);
    PutBe32(h + kHead + size, sum);
  }
  return d;
}

// user.dat of the player's save package (ReXGlue keeps the package unpacked), empty if none yet
inline fs::path ContainerFile() {
  std::error_code ec;
  const fs::path root = swospaths::ProfileDir();
  if (!fs::is_directory(root, ec)) return {};
  for (const auto& u : fs::directory_iterator(root, ec)) {
    const fs::path f = u.path() / L"58410869" / L"00000001" / L"user.dat" / L"user.dat";
    if (fs::is_regular_file(f, ec)) return f;
  }
  return {};
}

// save\ as it is: the game's files in it, name -> (size, time)
inline std::string Signature(std::set<std::string>* names = nullptr) {
  std::string sig;
  std::error_code ec;
  std::map<std::string, std::string> files;
  for (const auto& f : fs::directory_iterator(swospaths::SaveDir(), ec)) {
    if (!f.is_regular_file()) continue;
    const std::string n = f.path().filename().string();
    uint32_t t;
    if (!TypeOf(n, t)) continue;
    files[Upper(n)] = std::to_string(f.file_size(ec)) + ":" +
                      std::to_string(f.last_write_time(ec).time_since_epoch().count());
    if (names) names->insert(Upper(n));
  }
  for (const auto& [n, v] : files) sig += n + "=" + v + "\n";
  return sig;
}

inline fs::path SigFile() { return swospaths::ProfileDir() / L"saves.sig"; }

inline void StoreSignature() {
  const std::string s = Signature();
  WriteFile(SigFile(), std::vector<uint8_t>(s.begin(), s.end()));
}

inline bool SignatureStored(std::string& out) {
  std::vector<uint8_t> d;
  if (!ReadFile(SigFile(), d)) return false;
  out.assign(d.begin(), d.end());
  return true;
}

inline void MakeContainer();

inline std::set<std::string> Lines(const std::string& sig) {
  std::set<std::string> out;
  size_t o = 0;
  for (size_t e; (e = sig.find('\n', o)) != std::string::npos; o = e + 1) out.insert(sig.substr(o, e - o));
  return out;
}

// user.dat -> save\ (the files of the game's types that user.dat no longer has go)
inline void TakeApart() {
  const fs::path c = ContainerFile();
  std::vector<uint8_t> d;
  std::vector<Entry> entries;
  if (c.empty() || !ReadFile(c, d) || !Parse(d, entries)) return;
  std::error_code ec;
  fs::create_directories(swospaths::SaveDir(), ec);
  std::set<std::string> keep;
  for (const Entry& e : entries) {
    uint32_t t;
    if (e.name.empty() || e.name.find_first_of("\\/:*?\"<>|") != std::string::npos || !TypeOf(e.name, t)) {
      Log("not written as a file: \"%s\"", e.name);
      continue;
    }
    keep.insert(Upper(e.name));
    const fs::path f = swospaths::SaveDir() / e.name;
    std::vector<uint8_t> old;
    if (ReadFile(f, old) && old == e.data) continue;
    if (WriteFile(f, e.data)) Log("saved %s", e.name);
  }
  // a file goes only when the game removed what it had: it is in the stored signature as it is
  // now (a file put into save\ since is never removed, it goes into user.dat instead)
  std::string stored;
  SignatureStored(stored);
  const std::set<std::string> was = Lines(stored), now = Lines(Signature());
  bool added = false;
  for (const std::string& line : now) {
    const std::string n = line.substr(0, line.find('='));
    if (keep.count(n)) continue;
    if (was.count(line)) {
      if (fs::remove(swospaths::SaveDir() / n, ec)) Log("removed %s", n);
    } else {
      added = true;
    }
  }
  StoreSignature();
  if (added) MakeContainer();
}

// save\ -> user.dat
inline void MakeContainer() {
  const fs::path c = ContainerFile();
  if (c.empty()) return;  // no save package yet: the game makes it with its first save
  std::vector<uint8_t> d;
  std::vector<Entry> old;
  if (ReadFile(c, d)) Parse(d, old);
  std::set<std::string> names;
  Signature(&names);
  std::vector<Entry> entries;
  std::set<std::string> done;
  auto load = [&](const std::string& upperName, const Entry* was) {
    std::error_code ec;
    for (const auto& f : fs::directory_iterator(swospaths::SaveDir(), ec)) {
      const std::string n = f.path().filename().string();
      if (Upper(n) != upperName) continue;
      Entry e;
      e.name = was ? was->name : upperName;
      if (!TypeOf(e.name, e.type) || !ReadFile(f.path(), e.data) || e.data.empty()) return;
      if (e.name.size() > 63) {
        Log("name too long, left out: %s", n);
        return;
      }
      if (was) e.flags = was->flags;
      entries.push_back(std::move(e));
      done.insert(upperName);
      return;
    }
  };
  for (const Entry& e : old) {
    uint32_t t;
    if (e.name.empty() || e.name.find_first_of("\\/:*?\"<>|") != std::string::npos || !TypeOf(e.name, t))
      entries.push_back(e);  // (one that cannot be a file stays as it is)
    else if (names.count(Upper(e.name)) && !done.count(Upper(e.name)))
      load(Upper(e.name), &e);
  }
  for (const std::string& n : names)
    if (!done.count(n)) load(n, nullptr);
  if (WriteFile(c, Build(entries))) Log("user.dat made from save\\ (%s entries)", std::to_string(entries.size()));
  StoreSignature();
}

// the save class opens: user.dat as save\ has it
inline void BeforeOpen() {
  std::string stored;
  if (!SignatureStored(stored)) {
    TakeApart();  // the first time: the saves made before become files
    return;
  }
  if (Signature() != stored) MakeContainer();
}

// the save class closed after a use in `mode`
inline void AfterClose(uint32_t mode) {
  if (mode != 0) TakeApart();
}

}  // namespace swossaves
