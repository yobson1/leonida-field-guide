#pragma once
#include "collectibles.hpp"
#include "settings.hpp"
#include <optional>

namespace guide {
constexpr U explorationRoot = 0x71f42966;
constexpr U explorationFilter = 0xbc921ddd;
struct PinStyle {
  U style, sprite = 0, modifier = 0;
  bool fullSize = false;
  std::array<U, 4> palette{};
  std::optional<U> filter{};
  const PickupSettings *settings = nullptr;
};
constexpr PinStyle photoPin{0xbc921ddd, 0xf375e1f2, 0x707a120f, true};
void forgetPin(U handle);
U addPin(Word manager, const PinStyle &, Position, U label);
void stylePin(Word manager, U handle, const PinStyle &,
              uint8_t *startupMask = nullptr, bool created = false);
} // namespace guide
