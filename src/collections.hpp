#pragma once
#include "card_keys.hpp"
#include "cards.hpp"
#include "field_positions.hpp"

namespace guide {
constexpr PinStyle fieldPin(U sprite, U color, const PickupSettings *settings,
                            bool standalone = false) {
  auto pin = cardPin;
  pin.sprite = sprite;
  if (standalone)
    pin.palette[0] = color;
  pin.palette[1] = pin.palette[2] = color;
  pin.settings = settings;
  return pin;
}
inline constexpr Collection collections[] = {
    {Card, cardsTitle, cardPin, cardSets, cardKeys, cardPosition},
    {Meteor,
     meteorTitle,
     fieldPin(hash("blip_ambient_collectible_meteorite"), cardPin.palette[1],
              &meteorSettings, true),
     {},
     {},
     nullptr},
    {Flamingo,
     flamingoTitle,
     fieldPin(hash("blip_drugs_pack"), 0xb665ff, &flamingoSettings),
     {},
     {},
     nullptr},
};
constexpr const Collection *collectionFor(Kind kind) {
  for (auto &c : collections)
    if (c.kind == kind)
      return &c;
  return nullptr;
}
constexpr const PickupKey *findPickup(U pickup) {
  for (auto &c : collections) {
    auto it = std::ranges::lower_bound(c.keys, pickup, {}, &PickupKey::pickup);
    if (it != c.keys.end() && it->pickup == pickup)
      return &*it;
  }
  return nullptr;
}
constexpr bool isPickupId(U id) {
  for (auto &c : collections)
    if (std::ranges::contains(c.keys, id, &PickupKey::id))
      return true;
  return false;
}
inline constexpr size_t pickupCount = [] {
  size_t n = 0;
  for (auto &c : collections)
    n += c.keys.size();
  return n;
}();
static_assert([] {
  for (auto &c : collections)
    if (collectionFor(c.kind) != &c ||
        !std::ranges::is_sorted(c.keys, {}, &PickupKey::pickup))
      return false;
  return true;
}());
} // namespace guide
