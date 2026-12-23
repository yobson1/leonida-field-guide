#pragma once
#include "pins.hpp"
#include <algorithm>
#include <span>

namespace guide {
struct PickupKey {
  U pickup, id;
};
struct PickupPosition {
  U id;
  float x, y, z;
};
inline bool lookupPosition(std::span<const PickupPosition> positions, U id,
                           Position &pos) {
  auto it = std::ranges::lower_bound(positions, id, {}, &PickupPosition::id);
  if (it == positions.end() || it->id != id)
    return false;
  pos = {it->x, it->y, it->z, 0};
  return true;
}
struct PickupSet {
  U category, title;
};
struct Collection {
  Kind kind;
  U title;
  PinStyle pin;
  std::span<const PickupSet> sets;
  std::span<const PickupKey> keys;
  bool (*position)(U, Position &);
  // A collection without sets uses its own title for the location list.
  constexpr U groupTitle(U category) const {
    if (sets.empty())
      return title;
    auto it = std::ranges::find(sets, category, &PickupSet::category);
    return it == sets.end() ? 0 : it->title;
  }
  constexpr PinStyle icon() const {
    return {pin.style, pin.sprite, 0, false, pin.palette};
  }
};
} // namespace guide
