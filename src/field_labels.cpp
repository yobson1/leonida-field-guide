#include "field_positions.hpp"
#include <cstdio>

namespace guide {
namespace {
// The game stores a shared or empty name for these groups. Keep distinct
// text entries alive for the lifetime of the legend and map pins.
struct TextEntry {
  Word vtable;
  const char *words;
};
constexpr U count = meteorCount + flamingoCount;
std::array<TextEntry, count + 2> entries;
char names[count][32];
Word original;
Word __attribute__((ms_abi)) lookup(Word selector, U key, Word flag,
                                    Word extra) {
  if (key == meteorTitle)
    return Word(&entries[count]);
  if (key == flamingoTitle)
    return Word(&entries[count + 1]);
  if (key - fieldLabelBase < count)
    return Word(&entries[key - fieldLabelBase]);
  return reinterpret_cast<decltype(&lookup)>(original)(selector, key, flag,
                                                       extra);
}
} // namespace
void stageFieldLabels() {
  auto &api = host->detours;
  Word base = host->title_base, table = base + 0x6501a20;
  if (!api.install || readAt<Word>(table + 8) != base + 0x3756770) {
    logLine("Pickup label lookup unavailable");
    return;
  }
  for (U i = 0; i < count; ++i) {
    bool meteor = i < meteorCount;
    snprintf(names[i], sizeof names[i], "%s %03u",
             meteor ? "Meteorite" : "Cocaine Flamingo",
             meteor ? i + 1 : i + 1 - meteorCount);
    entries[i] = {table, names[i]};
  }
  entries[count] = {table, "Meteorites"};
  entries[count + 1] = {table, "Cocaine Flamingos"};
  constexpr uint8_t expected[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55,
                                  0x41, 0x54, 0x56, 0x57, 0x55, 0x53,
                                  0x48, 0x83, 0xec, 0x78};
  pengvin_detour_desc_t desc{sizeof(pengvin_detour_desc_t),
                             0,
                             base + 0x37580d0,
                             expected,
                             sizeof expected,
                             Word(&lookup),
                             &original};
  uint64_t handle{};
  auto result = api.install(api.ctx, &desc, &handle);
  report("Pickup label hook result=%d", int(result));
}
} // namespace guide
