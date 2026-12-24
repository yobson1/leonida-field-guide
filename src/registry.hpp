#pragma once
#include "collectibles.hpp"
#include "locations.hpp"
#include <fstream>

namespace guide {
struct Audit {
#ifdef GUIDE_SCAN_CARDS
  std::unordered_map<U, U> collectibleCategories;
#endif
  U pickups = 0;
  U photos[2] = {}, vectors[2] = {};
  U named = 0, age = 0;
  U totals[3] = {}, known[3] = {};
  struct ExplorationGroup {
    U known = 0;
    std::vector<Item> pins;
  };
  ExplorationGroup exploration[std::size(explorationNames)];
  void logExploration() const;
  std::ofstream file;
  U valid = 0, invalid = 0;
  U total = 0, matched = 0, locations = 0, group = 0, failures = 0, created = 0,
    removed = 0;
  bool done = false;
  std::unordered_map<U, U> categoryCounts;
  std::unordered_map<U, Kind> unresolved;
  struct Candidate {
    Position pos;
    U count = 0;
  };
  std::unordered_map<U, Candidate> byName;
  void start();
  // Only report exact registry ID matches, never dump arbitrary memory.
  template <size_t N>
  void references(U location, U index, const char *source,
                  const std::array<U, N> &words) {
    for (size_t j = 0; j < N; j++)
      if (unresolved.contains(words[j]) && file)
        file << "reference\t" << std::hex << location << std::dec << '\t'
             << index << '\t' << source << '\t' << 4 * j << '\t' << std::hex
             << words[j] << std::dec << '\n';
  }
  void inspectLocations();
};
extern Audit audit;

} // namespace guide
