#pragma once
#include "collectibles.hpp"
#include <optional>

namespace guide {
constexpr U explorationRoot = 0x71f42966;
constexpr U explorationCardFilter = 0xbc921ddd;
struct PinStyle {
  U style, sprite = 0, modifier = 0;
  bool fullSize = false;
  std::array<U, 4> palette{};
  std::optional<U> filter{};
  float radarRadius = 0;
};
constexpr PinStyle cardPin{0x50a12a3a,
                           hash("blip_collectible_card"),
                           0x707a120f,
                           true,
                           {0x111111, 0x64d4ff, 0x64d4ff, 0x888888},
                           {},
                           152.4f};
// Individual rows inherit the world pin style. Use the same artwork at every
// depth.
constexpr PinStyle cardLegendIcon{cardPin.style, cardPin.sprite, 0, false,
                                  cardPin.palette};
constexpr PinStyle photoPin{0xbc921ddd, 0xf375e1f2, 0x707a120f, true};
void forgetPin(U handle);
U addPin(Word manager, const PinStyle &, Position, U label);
void stylePin(Word manager, U handle, const PinStyle &,
              uint8_t *startupMask = nullptr, bool created = false);
} // namespace guide
