// swos_paths.h - where the port keeps the player's files, like OpenSWOS / SWOS United do
// (their src/swos_io.c: Documents\SWOS, Documents\SWOSUnited):
//
//   Documents\SWOSX\
//     SWOSX.toml   the settings (ReXGlue's app.config_file)
//     gamecontrollerdb.txt  SDL mappings for pads SDL does not know (hid.sdl.mappings_file)
//     assets\      the game's own files, imported from the player's copy (src/swos_import.h);
//                  used when title.game_root does not hold them
//     logs\        ReXGlue's log files (app.log_root)
//     save\        the saves, one file each (.HIL, .CAR, ..., OPTIONS.OPT; src/swos_saves.h)
//     replays\     the .XRP recordings and xrp.log
//     profile\     ReXGlue's per player data (app.user_root): the game's own save container
//                  user.dat, which src/swos_saves.h keeps in step with save\, and achievements
//
// SWOSX.toml and gamecontrollerdb.txt are written on the first start (WriteIfMissing). The
// folders the port kept next to the executable before (user\, replays\) are copied over once; the
// old ones stay. When Documents cannot be found or the folder not made, everything stays next to
// the executable (the settings in swos.toml there).
#pragma once

#include <windows.h>
#include <shlobj.h>

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace swospaths {

namespace fs = std::filesystem;

inline fs::path ExeDir() {
  wchar_t path[MAX_PATH];
  const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
  return fs::path(std::wstring(path, n)).parent_path();
}

// Documents\SWOSX, made if missing; empty when that fails.
inline fs::path MakeUserDir() {
  PWSTR docs = nullptr;
  fs::path dir;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &docs)) && docs) dir = fs::path(docs) / L"SWOSX";
  CoTaskMemFree(docs);
  if (dir.empty()) return {};
  std::error_code ec;
  fs::create_directories(dir, ec);
  return fs::is_directory(dir, ec) ? dir : fs::path();
}

// The player's folder: Documents\SWOSX, or the executable's folder (found once).
inline const fs::path& UserDir() {
  static const fs::path dir = [] {
    fs::path d = MakeUserDir();
    return d.empty() ? ExeDir() : d;
  }();
  return dir;
}

inline bool InDocuments() { return UserDir() != ExeDir(); }

inline fs::path ConfigFile() { return InDocuments() ? UserDir() / L"SWOSX.toml" : ExeDir() / L"swos.toml"; }
inline fs::path SaveDir() { return UserDir() / L"save"; }
inline fs::path ProfileDir() { return InDocuments() ? UserDir() / L"profile" : ExeDir() / L"user"; }
inline fs::path ReplayDir() { return UserDir() / L"replays"; }
inline fs::path LogDir() { return UserDir() / L"logs"; }
inline fs::path AssetsDir() { return UserDir() / L"assets"; }
inline fs::path PadsFile() { return UserDir() / L"gamecontrollerdb.txt"; }

// The first start with Documents\SWOSX: what was next to the executable comes along (copied).
inline void CopyOldFiles() {
  if (!InDocuments()) return;
  std::error_code ec;
  const fs::path exe = ExeDir();
  if (!fs::exists(ProfileDir(), ec)) {
    // (a first version of this layout kept ReXGlue's folders in save\: they move)
    std::vector<fs::path> dirs;
    if (fs::is_directory(SaveDir(), ec))
      for (const auto& e : fs::directory_iterator(SaveDir(), ec))
        if (e.is_directory()) dirs.push_back(e.path());
    const bool moved = !dirs.empty();
    if (moved) fs::create_directories(ProfileDir(), ec);
    for (const fs::path& d : dirs) fs::rename(d, ProfileDir() / d.filename(), ec);
    if (!moved && fs::is_directory(exe / L"user", ec)) fs::copy(exe / L"user", ProfileDir(), fs::copy_options::recursive, ec);
  }
  if (!fs::exists(ReplayDir(), ec) && fs::is_directory(exe / L"replays", ec))
    fs::copy(exe / L"replays", ReplayDir(), fs::copy_options::recursive, ec);
  for (const fs::path& d : {SaveDir(), ProfileDir(), ReplayDir(), LogDir()}) fs::create_directories(d, ec);
}

// A file the player keeps and may edit (SWOSX.toml, gamecontrollerdb.txt): `text` becomes it when
// it is not there yet (swos_defaults.h); one that is there is never touched.
inline void WriteIfMissing(const fs::path& file, const char* text) {
  std::error_code ec;
  if (fs::exists(file, ec)) return;
  const fs::path tmp = file.wstring() + L".tmp";
  if (FILE* f = _wfopen(tmp.c_str(), L"wb")) {
    const size_t n = std::strlen(text);
    const bool ok = std::fwrite(text, 1, n, f) == n;
    std::fclose(f);
    if (ok) fs::rename(tmp, file, ec);
    else fs::remove(tmp, ec);
  }
}

}  // namespace swospaths
