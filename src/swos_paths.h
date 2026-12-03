// swos_paths.h - where the port keeps the player's files, like OpenSWOS / SWOS United do
// (their src/swos_io.c: Documents\SWOS, Documents\SWOSUnited):
//
//   Documents\SWOSX\
//     SWOSX.toml   the settings (ReXGlue's app.config_file)
//     logs\        ReXGlue's log files (app.log_root)
//     save\        the saves (app.user_root)
//     replays\     the .XRP recordings and xrp.log
//
// The game's own data stays with the executable. On the first start the files the port kept next
// to the executable before (swos.toml, user\, replays\) are copied over; the old ones stay. When
// Documents cannot be found or the folder not made, everything stays next to the executable.
#pragma once

#include <windows.h>
#include <shlobj.h>

#include <filesystem>
#include <string>
#include <system_error>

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
inline fs::path SaveDir() { return InDocuments() ? UserDir() / L"save" : ExeDir() / L"user"; }
inline fs::path ReplayDir() { return UserDir() / L"replays"; }
inline fs::path LogDir() { return UserDir() / L"logs"; }

// The first start with Documents\SWOSX: what was next to the executable comes along (copied).
inline void CopyOldFiles() {
  if (!InDocuments()) return;
  std::error_code ec;
  const fs::path exe = ExeDir();
  if (!fs::exists(ConfigFile(), ec) && fs::exists(exe / L"swos.toml", ec))
    fs::copy_file(exe / L"swos.toml", ConfigFile(), ec);
  if (!fs::exists(SaveDir(), ec) && fs::is_directory(exe / L"user", ec))
    fs::copy(exe / L"user", SaveDir(), fs::copy_options::recursive, ec);
  if (!fs::exists(ReplayDir(), ec) && fs::is_directory(exe / L"replays", ec))
    fs::copy(exe / L"replays", ReplayDir(), fs::copy_options::recursive, ec);
  for (const fs::path& d : {SaveDir(), ReplayDir(), LogDir()}) fs::create_directories(d, ec);
}

}  // namespace swospaths
