#include "settings.hpp"

namespace guide {
bool anchorPosition(U id, U index, Position &p) {
  Word args[] = {id, index};
  alignas(16) Word result[4] = {};
  if (!host->natives.invoke(BLIP_COORDS, args, 2, result, 4))
    return false;
  memcpy(&p, result, sizeof p);
  return fabs(p.x) < 50000 && fabs(p.y) < 50000 && fabs(p.z) < 5000 &&
         fabs(p.x) + fabs(p.y) > 1;
}
// 1.0.2.1: a location has a list of typed attributes. Unlike the runtime
// label, the name attribute exists even before the spot is discovered.
U spotName(Word definition) {
  if (!definition)
    return 0;
  Word attributes = readAt<Word>(definition + 0x20);
  if (!attributes)
    return 0;
  auto header = readAt<std::array<U, 2>>(attributes);
  if (header[0] != 32 || (header[1] != 2 && header[1] != 3))
    return 0;
  Word entries = readAt<Word>(attributes + 8);
  if (!entries)
    return 0;
  // All 195 spot definitions in this build put the name first.
  auto pair = readAt<std::array<U, 2>>(entries);
  return pair[0] == 0xf9bfc9a0 ? pair[1] : 0;
}

std::atomic<U> billboardIds[std::size(billboardLabels)]{};
std::atomic<bool> haveBillboards{false};
size_t explorationIndex(U type) {
  for (size_t i = 0; i < billboards; ++i)
    if (type == explorationTypes[i])
      return i;
  for (auto k : aholTypes)
    if (type == k)
      return billboards - 1;
  return billboards;
}
const CategorySetting *categorySetting(Word definition) {
  U type, id;
  memcpy(&type, (const void *)(definition + 8), 4);
  for (size_t i = 0; i < std::size(spots); ++i)
    if (type == spots[i].type)
      return &spotSettings[i];
  memcpy(&id, (const void *)definition, 4);
  if (auto photo = photoCategory(id))
    return &explorationSettings[photo == boardCategory ? billboards : 6];
  auto index = explorationIndex(type);
  if (index != billboards)
    return &explorationSettings[index];
  if (haveBillboards && id)
    for (auto &candidate : billboardIds)
      if (candidate == id)
        return &explorationSettings[billboards];
  return nullptr;
}
bool trackLocation(Word definition) {
  auto category = categorySetting(definition);
  return category && category->enabled;
}

// Count only anchors linked by the game. A fallback coordinate marker must
// never be published in these slots: refresh destroys it every few frames.
bool gamePin(const Item &item) {
  if (!item.slot || readAt<Word>(host->title_base + 0x9e25078) != item.table)
    return false;
  auto slot = readAt<LocationSlot>(item.slot);
  if (slot.id != item.id || slot.anchors != 1 || !slot.runtime)
    return false;
  // DOES_BLIP_EXIST checks the calling script's handles. Native map
  // markers are instead owned by the location manager.
  return readAt<U>(slot.runtime + 0x2c) != 0;
}

// 1.0.2.1: each legend row starts with a location ID. Resolve it in the
// live registry so a new scan or a save change takes effect on next sort.
bool lookupRow(Word base, U id, LocationSlot &out) {
  U groups = readAt<U>(base + 0x9e25070);
  Word table = readAt<Word>(base + 0x9e25078);
  if (!id || !table || !std::has_single_bit(groups) || groups > 65536)
    return false;
  for (U probe = 0; probe < groups; ++probe) {
    U index = ((id >> 7) + probe) & (groups - 1);
    auto block = readAt<LocationGroup>(table + index * sizeof(LocationGroup));
    bool empty = false;
    for (size_t j = 0; j < 16; ++j) {
      auto &slot = block.slots[j];
      empty |= block.control[j] == 0x80;
      if (block.control[j] != (id & 127) || slot.id != id)
        continue;
      out = slot;
      return true;
    }
    if (empty)
      break;
  }
  return false;
}

} // namespace guide
