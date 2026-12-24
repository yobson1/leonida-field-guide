#pragma once
#include "locations.hpp"
namespace guide {
struct Visibility {
  std::atomic<int64_t> metres;
  bool visible(float squared) const {
    const float range = metres.load();
    return squared > 0 && squared <= range * range;
  }
};
struct PickupSettings {
  Visibility radar{100}, quick{50};
  std::atomic<bool> enabled{true};
};
inline PickupSettings cardSettings, meteorSettings, flamingoSettings;
struct CategorySetting {
  std::atomic<bool> enabled{true};
};
inline CategorySetting explorationSettings[std::size(explorationNames)],
    spotSettings[std::size(spots)];
const CategorySetting *categorySetting(Word definition);
void registerSettings(const pengvin_config_api_t &api);
} // namespace guide
