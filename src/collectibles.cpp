#include "collections.hpp"
#include "models.hpp"
#include <algorithm>

namespace guide {
Kind classify(U category, Word model) {
  for (auto seed : seeds)
    if (seed.key == model)
      return seed.kind;
  for (auto &c : collections)
    if (!c.sets.empty() && c.groupTitle(category))
      return c.kind;
  switch (category) {
  case 0x66d7b9dd:
    return Flamingo;
  case 0x364e85a0:
  case 0x6f99fad6:
    return Meteor;
  }
  // Candidate category spellings. Unknown categories stay hidden.
  static const auto categories = [] {
    std::unordered_map<U, Kind> result;
    const Seed names[] = {
        {"meteorite", Meteor},      {"trading_card", Card},
        {"collectable_card", Card}, {"collectible_card", Card},
        {"magazine", Magazine},     {"stunt_jump", Jump},
        {"stuntjump", Jump},        {"standout_car", Car},
        {"standout_vehicle", Car},  {"standoutcar", Car}};
    for (auto seed : names)
      for (auto prefix : {"", "collectable_", "collectable_category_",
                          "category_", "col_", "collectible_"})
        for (auto suffix : {"", "s"}) {
          char key[96];
          snprintf(key, sizeof key, "%s%s%s", prefix, seed.name, suffix);
          result[hash(key)] = seed.kind;
        }
    return result;
  }();
  auto it = categories.find(category);
  return it == categories.end() ? Unknown : it->second;
}
U photoCategory(U id) {
  static const auto ids = [] {
    std::array<U, 19> out{};
    for (U i = 0; i < out.size(); ++i) {
      char name[32];
      snprintf(name, sizeof name, "exconphotooplocation%03u",
               i < 4 ? 15 + i : 119 + i - 4);
      out[i] = hash(name);
    }
    return out;
  }();
  for (size_t i = 0; i < ids.size(); ++i)
    if (ids[i] == id)
      return i < 4 ? boardCategory : tagCategory;
  return 0;
}
bool photoVector(Word data, Position &pos) {
  auto fields = readAt<Word>(data + 0x60);
  U count = readAt<uint16_t>(data + 0x68);
  if (!fields || count > 256)
    return false;
  for (U i = 0; i < count; i++) {
    Word field = readAt<Word>(fields + 8 * i);
    if (!field || readAt<U>(field + 8) != 0x154d9b47 ||
        readAt<Word>(field) != host->title_base + 0x63ab940)
      continue;
    auto p = readAt<Position>(field + 16);
    if (fabs(p.x) < 50000 && fabs(p.y) < 50000 && fabs(p.z) < 5000 &&
        fabs(p.x) + fabs(p.y) > 1) {
      pos = p;
      return true;
    }
  }
  return false;
}

} // namespace guide
