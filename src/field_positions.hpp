#pragma once
#include "pickup.hpp"
namespace guide {
constexpr U meteorTitle = hash("lfg_meteorites"),
            flamingoTitle = hash("lfg_flamingos");
U fieldNumber(Kind kind, U id, Position &pos);
constexpr U fieldLabelBase = 0xf1640000;
constexpr U meteorCount = 312, flamingoCount = 125;
constexpr U fieldLabel(Kind kind, U number) {
  return fieldLabelBase + (kind == Meteor ? 0 : meteorCount) + number - 1;
}
void stageFieldLabels();
} // namespace guide
