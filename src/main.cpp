// swos - ReXGlue Recompiled Project

#include <rex/app/title_app.h>
#include <rex/settings_registry.h>

#include "generated/default/swos_init.h"
#include "swos_defaults.h"
#include "swos_paths.h"
#include "swos_settings.h"
#include "swos_import.h"
#include "swos_window.h"
#include "swos_keys.h"

#include <rex/kernel/title_paths.h>
#include <rex/kernel/title_runtime.h>
#include <rex/ui/ui_system.h>
#include <rex/utility.h>

class SwosApp : public rex::app::TitleApp {
 public:
  SwosApp() : TitleApp("swos", kPPCImageConfig) {}

 protected:
  // The player's files in Documents\SWOSX (src/swos_paths.h), set before the config file is read.
  rex::Result<void> OnConfigure(rex::SettingsRegistry& settings) override {
    swospaths::CopyOldFiles();
    // the first start: SWOSX.toml (every setting) and gamecontrollerdb.txt (pads SDL does not know)
    swospaths::WriteIfMissing(swospaths::ConfigFile(), swosdefault::kToml);
    swospaths::WriteIfMissing(swospaths::PadsFile(), swosdefault::kPads);
    const std::pair<const char*, std::filesystem::path> paths[] = {
        {"app.config_file", swospaths::ConfigFile()},
        {"app.user_root", swospaths::ProfileDir()},
        {"app.log_root", swospaths::LogDir()},
        {"hid.sdl.mappings_file", swospaths::PadsFile()},
    };
    for (const auto& [name, path] : paths) {
      const std::u8string u8 = path.u8string();
      const std::string text(reinterpret_cast<const char*>(u8.data()), u8.size());
      if (auto set = settings.SetText(rex::SettingLayer::kTitle, name, text); !set) return set;
    }
    // The window title: SWOS 2007, after the original project's name (SWOS2007: its executable and
    // build folder); SWOSX.toml can change it (ui.title). Without it ReXGlue shows its app name.
    if (auto set = settings.SetText(rex::SettingLayer::kTitle, "ui.title", "SWOS 2007"); !set) return set;
    if (auto registered = settings.Register(swosset::Get()); !registered) return registered;
    if (auto registered = settings.Register(swoskeys::Get()); !registered) return registered;
    return TitleApp::OnConfigure(settings);
  }

  // The game ended by itself (its own quit): the window closes, as a PC game does. ReXGlue would ask
  // "Restart / Exit" first. A data error or a system error keeps that prompt, so it is seen.
  void OnTitleExit(rex::kernel::TitleExitReason reason) override {
    if (reason == rex::kernel::TitleExitReason::kNormalExit || reason == rex::kernel::TitleExitReason::kHardExit) {
      rex::app::RequestShutdown(0);
      return;
    }
    TitleApp::OnTitleExit(reason);
  }

  // The game's files: where title.game_root says, else Documents\SWOSX\assets, imported from the
  // player's copy when not there yet (a path given on the command line, e.g. dropped onto the
  // executable, or picked in a dialog).
  rex::Result<void> OnInit() override {
    auto& root = GetTitleRuntime().GetTitlePaths().game_root;
    const auto args = GetArgs();
    const std::filesystem::path given = args.empty() ? std::filesystem::path() : std::filesystem::u8path(args.front());
    const std::filesystem::path configured = root.Get();
    const std::filesystem::path use = swosimport::EnsureGameFiles(configured, given);
    if (use.empty()) return rex::Err(rex::ErrorCategory::kConfig, "the game's files were not imported");
    if (use != configured) {
      const std::u8string u8 = use.u8string();
      if (auto set = root.SetText(rex::SettingLayer::kRuntime, std::string(reinterpret_cast<const char*>(u8.data()), u8.size()));
          !set)
        return set;
    }
    swoswindow::Start();  // Alt+Enter or F11: window <-> fullscreen
    auto init = TitleApp::OnInit();
    if (init && FindUI()) monitor_guard_ = GetUI().AddEventListener(monitor_keeper_);  // ui.monitor kept
    return init;
  }

  void OnRelease() override {
    monitor_guard_.Reset();
    TitleApp::OnRelease();
  }

 private:
  swoswindow::MonitorKeeper monitor_keeper_;
  rex::ScopeGuard monitor_guard_;  // after the keeper: removed first
};

REX_TITLE_APP(SwosApp)
