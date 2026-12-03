// swos - ReXGlue Recompiled Project

#include <rex/app/title_app.h>
#include <rex/settings_registry.h>

#include "generated/default/swos_init.h"
#include "swos_paths.h"
#include "swos_settings.h"

class SwosApp : public rex::app::TitleApp {
 public:
  SwosApp() : TitleApp("swos", kPPCImageConfig) {}

 protected:
  // The player's files in Documents\SWOSX (src/swos_paths.h), set before the config file is read.
  rex::Result<void> OnConfigure(rex::SettingsRegistry& settings) override {
    swospaths::CopyOldFiles();
    const std::pair<const char*, std::filesystem::path> paths[] = {
        {"app.config_file", swospaths::ConfigFile()},
        {"app.user_root", swospaths::ProfileDir()},
        {"app.log_root", swospaths::LogDir()},
    };
    for (const auto& [name, path] : paths) {
      const std::u8string u8 = path.u8string();
      const std::string text(reinterpret_cast<const char*>(u8.data()), u8.size());
      if (auto set = settings.SetText(rex::SettingLayer::kTitle, name, text); !set) return set;
    }
    if (auto registered = settings.Register(swosset::Get()); !registered) return registered;
    return TitleApp::OnConfigure(settings);
  }
};

REX_TITLE_APP(SwosApp)
