#pragma once
#include "game.hpp"
#include <optional>

namespace guide {
struct Block {
  U type, bytes;
  Word data;
  bool contains(Word p, U size) const {
    return data && p >= data && size <= bytes && p - data <= bytes - size;
  }
};
struct Interior {
  Block rooms{}, groups{}, objects{}, matrices{};
  U entities{};
  void add(Block b);
  std::optional<Position> world(Word placement, Position local) const;
};
} // namespace guide
