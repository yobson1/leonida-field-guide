#pragma once
#include "collectibles.hpp"

namespace guide {
constexpr U explorationRoot = 0x71f42966;
struct PinStyle {
  U style, sprite = 0, modifier = 0;
  bool fullSize = false;
  std::array<U, 4> palette{};
};
constexpr PinStyle cardPin{0xbc921ddd,
                           hash("blip_collectible_card"),
                           0x707a120f,
                           true,
                           {0x111111, 0x64d4ff, 0x64d4ff, 0x888888}};
// Legend entry 0x174b92bb has black-on-gold artwork. Its style hides
// coordinate blips on the pause map, so only use it for menu icons.
constexpr PinStyle cardLegendIcon{0x50a12a3a, cardPin.sprite, 0, false,
                                  cardPin.palette};
constexpr PinStyle photoPin{0xbc921ddd, 0xf375e1f2, 0x707a120f, true};
void forgetPin(U handle);
U addPin(Word manager, const PinStyle &, Position, U label);
void stylePin(Word manager, U handle, const PinStyle &);
} // namespace guide
