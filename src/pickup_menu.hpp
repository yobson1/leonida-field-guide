#pragma once
#include "collections.hpp"
namespace guide {
struct MenuEntry {
  U title;
  const Collection *owner;
  constexpr bool parent() const {
    return title == owner->title && !owner->sets.empty();
  }
};
template <auto &catalog> consteval auto makeMenu() {
  constexpr size_t count = [] {
    size_t n = std::size(catalog);
    for (auto &c : catalog)
      n += c.sets.size();
    return n;
  }();
  std::array<MenuEntry, count> result{};
  size_t i = 0;
  for (auto &c : catalog) {
    result[i++] = {c.title, &c};
    for (auto set : c.sets)
      result[i++] = {set.title, &c};
  }
  return result;
}
inline constexpr auto menu = makeMenu<collections>();
constexpr size_t menuIndex(U key) {
  return std::ranges::find(menu, key, &MenuEntry::title) - menu.begin();
}
static_assert([] {
  for (size_t i = 0; i < menu.size(); ++i)
    if (!menu[i].title || menuIndex(menu[i].title) != i)
      return false;
  return true;
}());
using LegendPath = std::array<U, 3>;
constexpr bool showPickup(LegendPath path, U set,
                          std::span<const MenuEntry> entries = menu) {
  if (path == LegendPath{})
    return true;
  if (path[0] != explorationRoot)
    return false;
  if (!path[1])
    return !path[2];
  auto entry = std::ranges::find(entries, set, &MenuEntry::title);
  if (entry == entries.end() || path[1] != entry->owner->title)
    return false;
  // Flat categories put the selected row in slot 2. Only grouped
  // collections use that slot as a filter for the visible set.
  return entry->owner->sets.empty() || !path[2] || path[2] == set;
}
void stagePickupMenu();
void syncPickup(Item &pickup, Word pool, LegendPath path);
void refreshLegendIcons(Word pool);
void refreshPickupRows();
void logPickupMenu();
} // namespace guide
