#pragma once
#include "cards.hpp"
#include "pins.hpp"

namespace guide {
constexpr U cardsTitle = 0x61ae48b9;
constexpr std::array<U, std::size(cardSets)> setTitles = {
    0xe5767501, 0x890edb04, 0x23fc3538, 0xe2e74171, 0x049b927d, 0x3efcd5c4,
    0xbf33a664, 0xdd3ebb4b, 0xb8894625, 0xa1a6f85b, 0xdc30948a, 0x582b8c82,
    0x0253fd21, 0xe4e490f6, 0xf72c9ac4, 0xa20ea6bc, 0x2d61a96f, 0x0ace3cde};
using LegendPath = std::array<U, 3>;
constexpr bool showCard(LegendPath path, U set) {
  if (path == LegendPath{})
    return true;
  if (path[0] != explorationRoot)
    return false;
  if (path[1] == cardsTitle)
    return !path[2] || path[2] == set;
  return !path[1] && !path[2];
}
void stageCardMenu();
void syncCard(Item &card, Word pool, LegendPath path);
void refreshLegendIcons(Word pool);
void refreshCardRows();
void logCardMenu();
} // namespace guide
