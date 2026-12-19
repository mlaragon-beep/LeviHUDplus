#include <algorithm>
#include <atomic>
#include <memory>
#include <string>
#include <string_view>

#include "Game.hpp"
#include "Overlay.hpp"
#include "Settings.hpp"
#include "pl/Config.hpp"
#include "pl/Input.hpp"
#include "pl/Mod.hpp"
#include "pl/ModMenu.hpp"

namespace {

constexpr const char *kTagModule = "hudplus.nametags";
constexpr const char *kCounterModule = "hudplus.itemcounter";

std::atomic_bool gEnabled{false};

bool parseBool(std::string_view v) {
  return v == "true" || v == "1" || v == "on" || v == "True" || v == "TRUE";
}
int parseInt(std::string_view v, int fallback) {
  try {
    return std::stoi(std::string(v));
  } catch (...) {
    return fallback;
  }
}

class HudPlus {
public:
  bool load(pl::mod::ModContext &ctx) {
    mLog = &ctx.logger();

    mSettingsFile = std::make_unique<pl::config::ConfigFile<hp::Settings>>(
        hp::Settings{}, ctx.configDir() / "config.json",
        ctx.configDir() / "config.schema.json");
    mSettingsFile->load();

    mBindingsFile = std::make_unique<pl::config::ConfigFile<hp::Bindings>>(
        hp::Bindings{}, ctx.configDir() / "bindings.json",
        ctx.configDir() / "bindings.schema.json");
    mBindingsFile->load();

    hp::Overlay::get().init(mSettingsFile->value(), [this](const hp::Settings &s) {
      mSettingsFile->value() = s;
      mSettingsFile->save();
    });

    // Touch callback is registered once; it is inert while the mod is disabled.
    pl::input::registerTouchCallback([](const pl::input::TouchEvent &e) {
      return gEnabled.load() && hp::Overlay::get().onTouch(e);
    });

    hp::Game::get().resolve(mBindingsFile->value(), *mLog);
    return true;
  }

  bool enable(pl::mod::ModContext &) {
    if (!hp::Game::get().install()) {
      mLog->error("could not install the game hook - check config/bindings.json");
      return false;
    }
    registerMenu();
    gEnabled = true;
    mLog->info("enabled");
    return true;
  }

  bool disable(pl::mod::ModContext &) {
    gEnabled = false;
    hp::Game::get().uninstall();
    hp::Overlay::get().clear();
    pl::modmenu::unregisterModule(kTagModule);
    pl::modmenu::unregisterModule(kCounterModule);
    return true;
  }

private:
  void registerMenu() {
    using pl::modmenu::ConfigType;
    const hp::Settings s = hp::Overlay::get().settings();
    auto b = [](bool v) { return std::string(v ? "true" : "false"); };
    auto i = [](int v) { return std::to_string(v); };

    (void)pl::modmenu::ModuleBuilder(kCounterModule, "Item Counter")
        .description("Shows how many blocks are in your inventory. Turn on "
                     "'Edit position' and drag it, or use the sliders.")
        .modId("HudPlus")
        .defaultEnabled(s.counterEnabled)
        .hideInHudEditor(true)
        .config("edit", "Edit position (drag)", ConfigType::Toggle, b(s.editMode))
        .config("x", "Position X %", ConfigType::SliderInt,
                i(static_cast<int>(s.counterX * 100)), "0", "98")
        .config("y", "Position Y %", ConfigType::SliderInt,
                i(static_cast<int>(s.counterY * 100)), "0", "98")
        .config("scale", "Size %", ConfigType::SliderInt, i(s.counterScalePct), "50", "250")
        .config("bg", "Background", ConfigType::Toggle, b(s.counterBackground))
        .onToggle([](std::string_view, bool on) {
          hp::Overlay::get().setCounterActive(on);
          hp::Overlay::get().modify(
              [&](hp::Settings &st) { st.counterEnabled = on; if (!on) st.editMode = false; }, true);
        })
        .onConfigChanged([](std::string_view, std::string_view key, std::string_view v) {
          hp::Overlay::get().modify(
              [&](hp::Settings &st) {
                if (key == "edit") st.editMode = parseBool(v);
                else if (key == "x") st.counterX = std::clamp(parseInt(v, 2), 0, 98) / 100.f;
                else if (key == "y") st.counterY = std::clamp(parseInt(v, 30), 0, 98) / 100.f;
                else if (key == "scale") st.counterScalePct = std::clamp(parseInt(v, 100), 50, 250);
                else if (key == "bg") st.counterBackground = parseBool(v);
              },
              true);
        })
        .registerModule();

    (void)pl::modmenu::ModuleBuilder(kTagModule, "Player Nametags")
        .description("Draws a username tag above other players. Set FOV to "
                     "match your in-game FOV so tags line up.")
        .modId("HudPlus")
        .defaultEnabled(s.nametagsEnabled)
        .hideInHudEditor(true)
        .config("fov", "FOV (match game)", ConfigType::SliderInt, i(s.fov), "30", "110")
        .config("dist", "Max distance", ConfigType::SliderInt, i(s.tagMaxDistance), "8", "160")
        .config("scale", "Size %", ConfigType::SliderInt, i(s.tagScalePct), "50", "250")
        .config("bg", "Background", ConfigType::Toggle, b(s.tagBackground))
        .config("showDist", "Show distance", ConfigType::Toggle, b(s.tagShowDistance))
        .onToggle([](std::string_view, bool on) {
          hp::Overlay::get().setNametagsActive(on);
          hp::Overlay::get().modify([&](hp::Settings &st) { st.nametagsEnabled = on; }, true);
        })
        .onConfigChanged([](std::string_view, std::string_view key, std::string_view v) {
          hp::Overlay::get().modify(
              [&](hp::Settings &st) {
                if (key == "fov") st.fov = std::clamp(parseInt(v, 70), 30, 110);
                else if (key == "dist") st.tagMaxDistance = std::clamp(parseInt(v, 64), 8, 160);
                else if (key == "scale") st.tagScalePct = std::clamp(parseInt(v, 100), 50, 250);
                else if (key == "bg") st.tagBackground = parseBool(v);
                else if (key == "showDist") st.tagShowDistance = parseBool(v);
              },
              true);
        })
        .registerModule();

    hp::Overlay::get().setCounterActive(s.counterEnabled);
    hp::Overlay::get().setNametagsActive(s.nametagsEnabled);
  }

  pl::log::Logger *mLog = nullptr;
  std::unique_ptr<pl::config::ConfigFile<hp::Settings>> mSettingsFile;
  std::unique_ptr<pl::config::ConfigFile<hp::Bindings>> mBindingsFile;
};

} // namespace

PL_REGISTER_MOD(HudPlus, HudPlus())
