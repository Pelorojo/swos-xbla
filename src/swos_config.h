// swos_config.h - one setting written into SWOSX.toml in place.
//
// ReXGlue's own save (the F4 window's Save) writes the whole file again, without its comments.
// The port's changes (F11 / Alt+Enter, keys changed in the F4 window) go in line by line: the line
// `key = ...` in [section] is replaced (a commented one, "# key = ...", is switched on), else
// added under [section], else [section] is added at the end. The rest stays as it is.
#pragma once

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

#include "swos_paths.h"

namespace swosconfig {

inline std::string Trim(const std::string& l) {
  const size_t a = l.find_first_not_of(" \t");
  return a == std::string::npos ? std::string() : l.substr(a);
}

// `value` as TOML text: true, 12, 'text'
inline void WriteSetting(const std::string& section, const std::string& key, const std::string& value) {
  const auto file = swospaths::ConfigFile();
  std::string text;
  {
    std::ifstream in(file, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    text = ss.str();
  }
  const std::string eol = text.find("\r\n") != std::string::npos ? "\r\n" : "\n";
  std::vector<std::string> lines;
  for (size_t o = 0; o < text.size();) {
    size_t e = text.find('\n', o);
    if (e == std::string::npos) e = text.size();
    std::string l = text.substr(o, e - o);
    if (!l.empty() && l.back() == '\r') l.pop_back();
    lines.push_back(l);
    o = e + 1;
  }
  const std::string header = "[" + section + "]";
  const std::string line = key + " = " + value;
  int at = -1, end = int(lines.size()), hit = -1;
  for (int i = 0; i < int(lines.size()); ++i) {
    const std::string t = Trim(lines[size_t(i)]);
    if (t.rfind("[", 0) == 0) {
      if (at >= 0 && end == int(lines.size())) end = i;
      if (at < 0 && t.rfind(header, 0) == 0) at = i;
      continue;
    }
    if (at < 0 || i >= end) continue;
    std::string k = t;
    const bool commented = k.rfind("#", 0) == 0;
    if (commented) k = Trim(k.substr(1));
    if (k.rfind(key, 0) == 0 && Trim(k.substr(key.size())).rfind("=", 0) == 0)
      if (hit < 0 || !commented) hit = i;  // the active line, else the commented one
  }
  if (hit >= 0) {
    lines[size_t(hit)] = line;
  } else if (at >= 0) {
    lines.insert(lines.begin() + at + 1, line);
  } else {
    lines.push_back("");
    lines.push_back(header);
    lines.push_back(line);
  }
  std::string out;
  for (const std::string& l : lines) out += l + eol;
  const auto tmp = file.wstring() + L".tmp";
  {
    std::ofstream o(tmp, std::ios::binary | std::ios::trunc);
    o << out;
    if (!o) return;
  }
  std::error_code ec;
  std::filesystem::rename(tmp, file, ec);
}

}  // namespace swosconfig
