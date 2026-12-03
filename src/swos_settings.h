// swos_settings.h - the port's own settings, [swos] in SWOSX.toml (registered in main.cpp).
#pragma once

#include <rex/setting.h>

namespace swosset {

class Settings final : public rex::SettingOwner {
 public:
  Settings() : SettingOwner("swos") {}

  // as SWOS United's [replays] auto_save: LATEST.XRP is always written, the dated copy only when on
  REX_SETTING(bool, auto_save, false,
              "Keep a dated copy of every match (replays\\YYYYMMDD-HHMMSS.XRP), not only LATEST.XRP");
};

inline Settings& Get() {
  static Settings owner;
  return owner;
}

}  // namespace swosset
