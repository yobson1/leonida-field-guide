#include "settings.hpp"
#include <string>

namespace guide {
namespace {
pengvin_utf8_t text(const std::string &s) {
  return {reinterpret_cast<const uint8_t *>(s.data()), s.size()};
}
template <class T> void changed(uintptr_t user, pengvin_config_id_t, T value) {
  reinterpret_cast<std::atomic<T> *>(user)->store(value);
}
void toggle(const pengvin_config_api_t &api, const std::string &key,
            const std::string &label, const std::string &description,
            std::atomic<bool> &value) {
  auto id =
      api.register_bool(api.ctx, text(key), text(label), text(description),
                        value.load(), changed<bool>, uintptr_t(&value));
  if (id)
    value = api.get_bool(api.ctx, id);
  else
    logLine("Failed to register pickup visibility toggle");
}
void registerPickup(const pengvin_config_api_t &api, const std::string &key,
                    const std::string &name, PickupSettings &settings) {
  toggle(api, key + "_enabled", name + " - Enabled",
         "Show uncollected items on the map and in the legend.",
         settings.enabled);
  auto channel = [&](const std::string &suffix, const std::string &label,
                     Visibility &v) {
    auto id = api.register_int(api.ctx, text(key + suffix + "_metres"),
                               text(name + " - " + label + " range (m)"),
                               text("Zero hides pins on this display. The "
                                    "minimap always shows the destination."),
                               v.metres.load(), 0, 3000, 1, changed<int64_t>,
                               uintptr_t(&v.metres));
    if (id)
      v.metres = api.get_int(api.ctx, id);
    else
      logLine("Failed to register pickup range");
  };
  channel("_radar", "Minimap", settings.radar);
  channel("_quick", "Quick Navigation", settings.quick);
}
} // namespace
void registerSettings(const pengvin_config_api_t &api) {
  if (!api.register_bool || !api.get_bool || !api.register_int || !api.get_int)
    return;
  constexpr const char *names[] = {"Stunt Jumps", "Knife Flights",
                                   "Base Jumps"};
  constexpr const char *keys[] = {"jumps",       "knife",      "base",
                                  "curiosities", "landmarks",  "sculptures",
                                  "murals",      "underwater", "bridges",
                                  "tags",        "ahol",       "billboards"};
  static_assert(std::size(names) == std::size(spots) &&
                std::size(keys) ==
                    std::size(names) + std::size(explorationNames));
  for (size_t i = 0; i < std::size(keys); ++i) {
    constexpr size_t n = std::size(names);
    toggle(api, std::string("show_") + keys[i],
           i < n ? names[i] : explorationNames[i - n],
           "Show this category on the map.",
           (i < n ? spotSettings[i] : explorationSettings[i - n]).enabled);
  }

  registerPickup(api, "cards", "Cards", cardSettings);
  registerPickup(api, "meteorites", "Meteorites", meteorSettings);
  registerPickup(api, "flamingos", "Cocaine Flamingos", flamingoSettings);
}
} // namespace guide
