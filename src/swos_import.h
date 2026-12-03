// swos_import.h - the game's files from what a player has: they cannot come with the port.
//
// The port needs the files of the game's Xbox LIVE Arcade package (title 58410869): default.xex,
// SWOS.xzp, data\... They go to Documents\SWOSX\assets (src/swos_paths.h), taken from
//   - the package as the console keeps it (Content\0000000000000000\58410869\000D0000\<id>,
//     an STFS container, magic LIVE, PIRS or "CON "), copied off its drive or a USB stick;
//   - a .zip holding that package (as the No-Intro set has it) or the files themselves;
//   - a folder with the files (its default.xex chosen), as an emulator keeps them unpacked.
// Every file is checked against src/swos_import_manifest.h (size and SHA-1 of the version this
// port is recompiled from): default.xex has to be that one, every file has to be there; changed
// data files (an updated team database) are taken as they are and named in the report.
#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include <commdlg.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <system_error>
#include <vector>

#include "miniz_port.h"
#include "swos_import_manifest.h"
#include "swos_paths.h"

namespace swosimport {

namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;
using Files = std::map<std::string, Bytes>;  // path (forward slashes) -> bytes

inline uint32_t Be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
inline uint16_t Le16(const uint8_t* p) { return uint16_t(p[0] | p[1] << 8); }
inline uint32_t Le24(const uint8_t* p) { return uint32_t(p[0] | p[1] << 8 | p[2] << 16); }
inline uint32_t Le32(const uint8_t* p) { return Le24(p) | uint32_t(p[3]) << 24; }

inline std::string Key(std::string p) {
  for (char& c : p) c = c == '\\' ? '/' : char(std::tolower(uint8_t(c)));
  return p;
}

inline std::string Sha1(const Bytes& d) {
  BCRYPT_ALG_HANDLE alg = nullptr;
  BCRYPT_HASH_HANDLE h = nullptr;
  uint8_t out[20] = {};
  if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA1_ALGORITHM, nullptr, 0) == 0) {
    if (BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0) == 0) {
      BCryptHashData(h, const_cast<PUCHAR>(d.data()), ULONG(d.size()), 0);
      BCryptFinishHash(h, out, sizeof out, 0);
      BCryptDestroyHash(h);
    }
    BCryptCloseAlgorithmProvider(alg, 0);
  }
  static const char* hex = "0123456789abcdef";
  std::string s;
  for (uint8_t b : out) {
    s += hex[b >> 4];
    s += hex[b & 15];
  }
  return s;
}

inline bool ReadAll(const fs::path& p, Bytes& out) {
  std::ifstream f(p, std::ios::binary);
  if (!f) return false;
  f.seekg(0, std::ios::end);
  const std::streamoff n = f.tellg();
  if (n < 0 || n > (std::streamoff(1) << 31)) return false;
  out.resize(size_t(n));
  f.seekg(0);
  f.read(reinterpret_cast<char*>(out.data()), n);
  return bool(f);
}

inline bool IsPackage(const Bytes& d) {
  return d.size() > 0x1000 && (std::memcmp(d.data(), "LIVE", 4) == 0 || std::memcmp(d.data(), "PIRS", 4) == 0 ||
                               std::memcmp(d.data(), "CON ", 4) == 0);
}

// ---- the console's package (STFS) ----------------------------------------------------------

inline bool ReadPackage(const Bytes& d, Files& out, std::string& why) {
  if (!IsPackage(d)) {
    why = "not an Xbox 360 package";
    return false;
  }
  if (Be32(d.data() + 0x360) != 0x58410869) {
    why = "an Xbox 360 package, but not Sensible World of Soccer's";
    return false;
  }
  const uint32_t header = Be32(d.data() + 0x340);
  const uint64_t first = (uint64_t(header) + 0xFFF) & ~uint64_t(0xFFF);
  const uint8_t* vd = d.data() + 0x379;
  const int shift = (vd[2] & 1) ? 0 : 1;  // a read-only package keeps one hash table per level
  const uint32_t tableBlocks = Le16(vd + 3), tableStart = Le24(vd + 5);
  auto offset = [&](uint32_t b) -> uint64_t {
    uint64_t blk = b + (uint64_t((b + 0xAA) / 0xAA) << shift);
    if (b >= 0xAA) {
      blk += uint64_t((b + 0x70E4) / 0x70E4) << shift;
      if (b >= 0x70E4) blk += uint64_t(1) << shift;
    }
    return first + blk * 0x1000;
  };
  struct Entry {
    std::string name;
    bool dir, contiguous;
    uint32_t blocks, start, size;
    int16_t parent;
  };
  std::vector<Entry> entries;
  for (uint32_t t = 0; t < tableBlocks; ++t) {
    const uint64_t o = offset(tableStart + t);
    if (o + 0x1000 > d.size()) {
      why = "the package is cut short";
      return false;
    }
    for (int k = 0; k < 0x40; ++k) {
      const uint8_t* e = d.data() + o + k * 0x40;
      const int len = e[0x28] & 0x3F;
      if (!len) continue;
      entries.push_back({std::string(reinterpret_cast<const char*>(e), size_t(len)), (e[0x28] & 0x80) != 0,
                         (e[0x28] & 0x40) != 0, Le24(e + 0x29), Le24(e + 0x2F), Be32(e + 0x34),
                         int16_t(e[0x32] << 8 | e[0x33])});
    }
  }
  for (const Entry& e : entries) {
    if (e.dir) continue;
    std::string path = e.name;
    for (int16_t p = e.parent, guard = 0; p >= 0 && size_t(p) < entries.size() && guard < 32; ++guard) {
      path = entries[size_t(p)].name + "/" + path;
      p = entries[size_t(p)].parent;
    }
    if (!e.contiguous && e.blocks > 1) {
      why = "a package laid out in a way this import does not read (" + path + ")";
      return false;
    }
    Bytes data;
    data.reserve(e.size);
    for (uint32_t k = 0; k < e.blocks && data.size() < e.size; ++k) {
      const uint64_t o = offset(e.start + k);
      const size_t n = std::min<size_t>(0x1000, e.size - data.size());
      if (o + n > d.size()) {
        why = "the package is cut short";
        return false;
      }
      data.insert(data.end(), d.begin() + o, d.begin() + o + n);
    }
    out[path] = std::move(data);
  }
  return true;
}

// ---- a .zip --------------------------------------------------------------------------------

inline bool ReadZip(const Bytes& z, Files& out, std::string& why) {
  size_t eocd = std::string::npos;
  for (size_t i = z.size() >= 22 ? z.size() - 22 : 0; i + 22 <= z.size() && i + 0x10000 + 22 >= z.size(); --i) {
    if (Le32(z.data() + i) == 0x06054B50) {
      eocd = i;
      break;
    }
    if (i == 0) break;
  }
  if (eocd == std::string::npos) {
    why = "a damaged .zip";
    return false;
  }
  const uint32_t count = Le16(z.data() + eocd + 10);
  size_t cd = Le32(z.data() + eocd + 16);
  Files raw;
  for (uint32_t i = 0; i < count; ++i) {
    if (cd + 46 > z.size() || Le32(z.data() + cd) != 0x02014B50) {
      why = "a damaged .zip";
      return false;
    }
    const uint8_t* c = z.data() + cd;
    const uint16_t method = Le16(c + 10), nameLen = Le16(c + 28);
    const uint32_t packed = Le32(c + 20), size = Le32(c + 24), local = Le32(c + 42);
    const std::string name(reinterpret_cast<const char*>(c + 46), nameLen);
    cd += 46 + nameLen + Le16(c + 30) + Le16(c + 32);
    if (name.empty() || name.back() == '/') continue;
    if (size_t(local) + 30 > z.size() || Le32(z.data() + local) != 0x04034B50) {
      why = "a damaged .zip";
      return false;
    }
    const size_t at = local + 30 + Le16(z.data() + local + 26) + Le16(z.data() + local + 28);
    if (at + packed > z.size()) {
      why = "a damaged .zip";
      return false;
    }
    Bytes data;
    if (method == 0) {
      data.assign(z.begin() + at, z.begin() + at + packed);
    } else if (method == 8) {
      size_t n = 0;
      void* p = tinfl_decompress_mem_to_heap(z.data() + at, packed, &n, 0);
      if (!p || n != size) {
        if (p) mz_free(p);
        why = "a .zip this import cannot unpack (" + name + ")";
        return false;
      }
      data.assign(static_cast<uint8_t*>(p), static_cast<uint8_t*>(p) + n);
      mz_free(p);
    } else {
      why = "a .zip packed in a way this import does not unpack (" + name + ")";
      return false;
    }
    raw[name] = std::move(data);
  }
  for (auto& [name, data] : raw)  // the package in it
    if (IsPackage(data)) return ReadPackage(data, out, why);
  for (auto& [name, data] : raw) {  // or the files: where default.xex is, is the top
    const std::string k = Key(name);
    if (k == "default.xex" || (k.size() > 12 && k.compare(k.size() - 12, 12, "/default.xex") == 0)) {
      const size_t top = name.size() - 11;
      for (auto& [n, dd] : raw)
        if (n.size() > top && Key(n.substr(0, top)) == Key(name.substr(0, top))) out[n.substr(top)] = std::move(dd);
      return true;
    }
  }
  why = "a .zip without the game in it";
  return false;
}

// ---- a folder ------------------------------------------------------------------------------

inline bool ReadFolder(const fs::path& dir, Files& out, std::string& why) {
  std::error_code ec;
  for (auto it = fs::recursive_directory_iterator(dir, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
    if (!it->is_regular_file()) continue;
    const std::string rel = fs::relative(it->path(), dir, ec).generic_string();
    Bytes d;
    if (!ReadAll(it->path(), d)) {
      why = "cannot read " + rel;
      return false;
    }
    out[rel] = std::move(d);
  }
  return true;
}

// ---- checking and writing ------------------------------------------------------------------

struct Result {
  bool ok = false;
  std::string why;                    // when not
  std::vector<std::string> changed;   // data files not as the package has them (taken)
  std::vector<std::string> extra;     // data files the package does not have (taken)
};

inline Result Check(Files& files) {
  Result r;
  std::map<std::string, std::string> byKey;
  for (auto& [p, d] : files) byKey[Key(p)] = p;
  std::vector<std::string> missing;
  Files keep;
  for (const ManifestEntry& m : kManifest) {
    auto it = byKey.find(Key(m.path));
    if (it == byKey.end()) {
      missing.push_back(m.path);
      continue;
    }
    Bytes& d = files[it->second];
    const bool same = d.size() == m.size && Sha1(d) == m.sha1;
    if (!same && Key(m.path) == "default.xex") {
      r.why = "default.xex is another version of the game than the one this port is made from";
      return r;
    }
    if (!same) r.changed.push_back(m.path);
    keep[m.path] = std::move(d);
    byKey.erase(it);
  }
  if (!missing.empty()) {
    r.why = std::to_string(missing.size()) + " of the game's files are missing, the first: " + missing.front();
    return r;
  }
  for (auto& [k, p] : byKey)  // more under data\ (an updated database's files) come along
    if (k.rfind("data/", 0) == 0) {
      r.extra.push_back(p);
      keep[p] = std::move(files[p]);
    }
  files = std::move(keep);
  r.ok = true;
  return r;
}

inline bool Write(const Files& files, const fs::path& dest, std::string& why) {
  std::error_code ec;
  const fs::path tmp = dest.wstring() + L".import";
  fs::remove_all(tmp, ec);
  for (const auto& [p, d] : files) {
    const fs::path f = tmp / fs::u8path(p);
    fs::create_directories(f.parent_path(), ec);
    std::ofstream o(f, std::ios::binary | std::ios::trunc);
    o.write(reinterpret_cast<const char*>(d.data()), std::streamsize(d.size()));
    if (!o) {
      why = "cannot write " + f.string();
      fs::remove_all(tmp, ec);
      return false;
    }
  }
  fs::remove_all(dest, ec);
  fs::rename(tmp, dest, ec);
  if (ec) {
    why = "cannot put the files into " + dest.string();
    return false;
  }
  return true;
}

// One source -> Documents\SWOSX\assets.
inline Result Import(const fs::path& source) {
  Result r;
  Files files;
  std::error_code ec;
  bool read = false;
  if (fs::is_directory(source, ec)) {
    read = ReadFolder(source, files, r.why);
  } else if (Key(source.filename().string()) == "default.xex") {
    read = ReadFolder(source.parent_path(), files, r.why);
  } else {
    Bytes d;
    if (!ReadAll(source, d)) {
      r.why = "cannot read the file";
      return r;
    }
    if (d.size() > 4 && Le32(d.data()) == 0x04034B50)
      read = ReadZip(d, files, r.why);
    else
      read = ReadPackage(d, files, r.why);
  }
  if (!read) return r;
  r = Check(files);
  if (r.ok && !Write(files, swospaths::AssetsDir(), r.why)) r.ok = false;
  return r;
}

// ---- asking the player ---------------------------------------------------------------------

inline std::wstring Wide(const std::string& s) {
  std::wstring w(s.size(), L'\0');
  const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), int(w.size()));
  w.resize(n > 0 ? size_t(n) : 0);
  return w;
}

inline bool AskForSource(fs::path& out) {
  wchar_t file[MAX_PATH * 4] = {};
  OPENFILENAMEW ofn{};
  ofn.lStructSize = sizeof ofn;
  ofn.lpstrFilter =
      L"Sensible World of Soccer (Xbox 360): package, .zip or default.xex\0*.*\0";
  ofn.lpstrFile = file;
  ofn.nMaxFile = DWORD(std::size(file));
  ofn.lpstrTitle = L"SWOS XBLA: where is the game?";
  ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
  if (!GetOpenFileNameW(&ofn)) return false;
  out = file;
  return true;
}

// The folder the game's files are in: `configured` when they are there, else Documents\SWOSX\
// assets, imported first if need be (from `given`, a path on the command line, or what the
// player picks). Empty when the player gave up.
inline fs::path EnsureGameFiles(const fs::path& configured, const fs::path& given) {
  std::error_code ec;
  if (!configured.empty() && fs::exists(configured / L"default.xex", ec)) return configured;
  const fs::path assets = swospaths::AssetsDir();
  if (fs::exists(assets / L"default.xex", ec)) return assets;
  fs::path source = given;
  for (;;) {
    if (source.empty()) {
      const int a = MessageBoxW(nullptr,
                                L"The port needs the game's files, which it cannot come with.\n\n"
                                L"Choose Sensible World of Soccer's Xbox 360 package: the file from the console's "
                                L"drive (Content\\0000000000000000\\58410869\\000D0000\\...), a .zip holding it, "
                                L"or default.xex in a folder with the game's files.\n\n"
                                L"They are copied to Documents\\SWOSX\\assets.",
                                L"SWOS XBLA", MB_OKCANCEL | MB_ICONINFORMATION);
      if (a != IDOK || !AskForSource(source)) return {};
    }
    const Result r = Import(source);
    if (r.ok) {
      if (!r.changed.empty() || !r.extra.empty()) {
        std::string s = "The game's files are in Documents\\SWOSX\\assets.\n\n";
        if (!r.changed.empty())
          s += std::to_string(r.changed.size()) + " data files differ from the package (taken as they are), e.g. " +
               r.changed.front() + ".\n";
        if (!r.extra.empty())
          s += std::to_string(r.extra.size()) + " data files more than the package has (taken), e.g. " +
               r.extra.front() + ".\n";
        MessageBoxW(nullptr, Wide(s).c_str(), L"SWOS XBLA", MB_OK | MB_ICONINFORMATION);
      }
      return assets;
    }
    MessageBoxW(nullptr, Wide("This cannot be used: " + r.why + ".").c_str(), L"SWOS XBLA",
                MB_OK | MB_ICONWARNING);
    source.clear();
  }
}

}  // namespace swosimport
