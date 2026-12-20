#pragma once
#include "collectibles.hpp"

namespace guide {
inline constexpr U cardSets[] = {
    0x37aacdeb, // Hooker
    0x625a514b, // Corkers
    0xa8f0c2a4, // N1N
    0xeb907d34, // JOH
    0x3cd75889, // Eduni
    0x391aba4a, // Manatees
    0x9b43798c, // Ratface
    0x9ec78382, // Amhero
    0x7022de09, // Clubfutbol
    0x9f5cb6bb, // Flamingos
    0x5858c849, // Narcos
    0xc8cbcef0, // Panic
    0x407d0d25, // Wrath
    0x22a9e522, // Pounders
    0xace19ade, // Penetrators
    0xd1560387, // Swingers
    0x55f2b609, // Delights
    0x9a753087, // BY_Wrestling
};
struct CardRecord {
  U id, label;
  Word model;
  bool located = false;
};
struct CardTracker {
  std::array<std::vector<CardRecord>, std::size(cardSets)> sets;
  std::unordered_map<Word, std::pair<size_t, size_t>> models;
  U searches = 0, located = 0, checked = 0;
  void poll();
  void publishMetadata();
};
} // namespace guide
