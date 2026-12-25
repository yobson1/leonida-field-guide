#include "pickup_menu.hpp"
#include "pins.hpp"
#include <algorithm>
#include <memory>

namespace guide {
namespace {
// Pause map 1.0.2.1. The game retains definition pointers after indexing
// the resource. Only copy the branch we extend. No game-owned arrays grow.
struct NodeList {
  U capacity, count;
  struct MenuNode *data;
};
struct MenuNode {
  U key, pad;
  NodeList children, other;
};
struct Layout {
  NodeList roots;
  std::byte rest[104];
};
static_assert(sizeof(MenuNode) == 40);
Layout layout;
MenuNode roots[10], sections[3], collectors[2 + std::size(collections)],
    sets[menu.size()];
struct Config {
  U key, pad, flags, label, sprite, style, unused, rule;
  U extra[6];
};
Config makeConfig(U key, const Collection &owner, bool parent) {
  return {key,
          0,
          parent ? 16u : 8u,
          key,
          owner.pin.sprite,
          owner.pin.style,
          0,
          0xe145e453,
          {}};
}
struct alignas(16) ConfigGroup {
  uint8_t control[16];
  Config slots[16];
};
static_assert(sizeof(ConfigGroup) == 0x390);
ConfigGroup configs[menu.size()];
std::atomic<U> builds{}, definitions{}, queries{};

void extend(uintptr_t, pengvin_regs_t *r) {
  auto source = reinterpret_cast<const Layout *>(r->rdx);
  if (!source || source->roots.count != 10 || !source->roots.data)
    return;
  auto root = std::find_if(source->roots.data, source->roots.data + 10,
                           [](auto &n) { return n.key == explorationRoot; });
  if (root == source->roots.data + 10 || root->children.count != 3 ||
      !root->children.data)
    return;
  auto group = root->children.data + 1;
  if (group->key != 0x3f405da7 || group->children.count != 2 ||
      !group->children.data)
    return;
  layout = *source;
  std::copy_n(source->roots.data, 10, roots);
  layout.roots = {10, 10, roots};
  std::copy_n(root->children.data, 3, sections);
  roots[root - source->roots.data].children = {3, 3, sections};
  std::copy_n(group->children.data, 2, collectors);
  sections[1].children = {std::size(collectors), std::size(collectors),
                          collectors};
  for (size_t i = 0; i < std::size(collections); ++i) {
    auto &c = collections[i];
    U count = c.sets.size();
    auto children = count ? sets + menuIndex(c.title) + 1 : nullptr;
    collectors[2 + i] = {c.title, 0, {count, count, children}, {}};
    for (size_t j = 0; j < count; ++j)
      children[j].key = c.sets[j].title;
  }
  r->rdx = reinterpret_cast<Word>(&layout);
  ++builds;
}

// Direct just the custom key's lookup to a private, single-group hash
// table. The game's own constructor still builds the runtime category.
void configLookup(uintptr_t, pengvin_regs_t *r) {
  U key = r->r9;
  auto index = menuIndex(key);
  if (index == menu.size())
    return;
  r->rdx = reinterpret_cast<Word>(&configs[index]);
  r->r8 = 0; // group mask
  ++definitions;
}
struct Row {
  U label, pad[3];
  Position pos;
};
struct Slot {
  U key, pad, capacity, count;
  const void *data;
};
struct alignas(16) RowGroup {
  uint8_t control[16];
  Slot slots[16];
};
static_assert(sizeof(RowGroup) == 0x190 && sizeof(Row) == 32);
// A native legend row has two more indices besides the set -> row list.
// Navigation maps the row to its parent. Let the game create and cache its
// own legend icon via pickupConfig. Only locationBlip returns the world pin.
struct Detail {
  const Collection *owner{};
  Config config{};
  RowGroup parents{};
  std::atomic<U> handle{}, legendHandle{};
};
struct List {
  RowGroup group{};
  std::vector<Row> rows, original;
  std::unique_ptr<Detail[]> details;
};
// Readers can retain the array while sorting. Publish complete, stable
// lists and retain previous versions for the menu's lifetime.
std::atomic<List *> published[menu.size()]{};
std::vector<std::unique_ptr<List>> storage;
std::atomic<U> parents{}, names{}, coords{}, legendTints{};
Detail *detail(U label) {
  if (!label)
    return nullptr;
  for (auto &entry : published) {
    auto list = entry.load();
    if (!list)
      continue;
    auto it = std::ranges::find(list->original, label, &Row::label);
    if (it != list->original.end())
      return &list->details[it - list->original.begin()];
  }
  return nullptr;
}
void parentLookup(uintptr_t site, pengvin_regs_t *r) {
  auto d = detail(site == 0x2b1ad47 ? r->rdi : r->rcx);
  if (!d)
    return;
  if (site == 0x2b1ad47) {
    r->rax = Word(&d->parents);
    r->r8 = 1;
  } else {
    r->r8 = Word(&d->parents);
    r->r9 = 1;
  }
  ++parents;
}
std::array<std::atomic<U>, menu.size()> legendHandles{};
// Index by pool slot, retaining the generation so a reused slot cannot
// inherit the previous legend row's colours.
std::array<std::atomic<Word>, 65536> legendOwners{};
void registerLegendPin(U handle, Kind kind) {
  if (handle && (handle >> 8) < legendOwners.size())
    legendOwners[handle >> 8].store((Word(handle) << 32) | U(kind),
                                    std::memory_order_relaxed);
}
std::atomic<U> paletteRepairs{};
// 1.0.2.1: after 2a730f0 resolves the style, the legend caches colour
// IDs separately from the map pin's RGB palette. R15 is the source pin.
// Change only this draw's foreground/background, preserving the sprite.
void applyLegendColours(uintptr_t, pengvin_regs_t *r) {
  if (!r->r15 || !r->rsp)
    return;
  const U handle = readAt<U>(r->r15 + 0x140);
  if (!handle || (handle >> 8) >= legendOwners.size())
    return;
  const Word token = legendOwners[handle >> 8].load(std::memory_order_relaxed);
  if ((token >> 32) != handle)
    return;
  const auto owner = collectionFor(static_cast<Kind>(U(token)));
  if (!owner || owner->kind == Card)
    return;
  auto *draw = reinterpret_cast<U *>(r->rsp + 0x60);
  if (draw[2] != owner->pin.sprite)
    return;
  constexpr U gold = 0x75075276, pink = 0x370af0f8, black = 0x8f8e8f11;
  if (owner->kind == Meteor)
    draw[0] = draw[1] = gold;
  else if (owner->kind == Flamingo) {
    draw[0] = black;
    draw[1] = pink;
  } else
    return;
  ++paletteRepairs;
}
void legendIcon(uintptr_t, pengvin_regs_t *r) {
  U key = readAt<U>(r->rsi);
  auto i = menuIndex(key);
  U handle = readAt<U>(r->rdi + 0x140);
  const Collection *owner;
  if (i != menu.size()) {
    legendHandles[i].store(handle);
    owner = menu[i].owner;
  } else if (auto d = detail(key)) {
    d->legendHandle.store(handle);
    owner = d->owner;
  } else
    return;
  registerLegendPin(handle, owner->kind);
  stylePin(readAt<Word>(host->title_base + 0x7bc6828), handle, owner->icon());
  ++legendTints;
}
// PengVIn skippable calls use zero to run the original function.
// The map script resolves individual location rows via 3ce31f0, passing
// the row key by address. Return the existing named coordinate pin only for
// active pickup rows. A zero result lets PengVIn run the original lookup.
std::atomic<U> pickupBlips{}, pendingBlips{};
void locationBlip(uintptr_t, pengvin_regs_t *r) {
  r->rax = 0;
  if (!r->rcx)
    return;
  U key;
  memcpy(&key, reinterpret_cast<const void *>(r->rcx), sizeof key);
  if (auto d = detail(key)) {
    r->rax = d->handle.load();
    if (r->rax)
      ++pickupBlips;
    else
      ++pendingBlips;
  }
}
void pickupConfig(uintptr_t, pengvin_regs_t *r) {
  auto d = detail(r->rcx);
  r->rax = d ? Word(&d->config.flags) : 0;
  if (d)
    ++names;
}
void pickupCoords(uintptr_t, pengvin_regs_t *r) {
  r->rax = 0;
  if (!r->rcx)
    return;
  for (auto &entry : published) {
    auto list = entry.load();
    if (!list)
      continue;
    auto it = std::ranges::find(list->original, U(r->rdx), &Row::label);
    if (it == list->original.end())
      continue;
    memcpy(reinterpret_cast<void *>(r->rcx), &it->pos, sizeof(Position));
    r->rax = r->rcx;
    ++coords;
    return;
  }
}
void rowLookup(uintptr_t site, pengvin_regs_t *r) {
  auto i = menuIndex(r->rcx);
  if (i == menu.size())
    return;
  auto list = published[i].load();
  if (!list)
    return;
  Word table = reinterpret_cast<Word>(&list->group);
  switch (site) {
  case 0x2b15ad4:
    r->rsi = table;
    r->rax = 1;
    break;
  case 0x2b16307:
    r->rax = table;
    r->r8 = 1;
    break;
  case 0x2b16422:
    r->rdx = table;
    r->r9 = 1;
    break;
  }
  ++queries;
}
} // namespace
void syncPickup(Item &pickup, Word pool, LegendPath path) {
  // Keep the handle alive across filters so a waypoint stays attached.
  auto owner = collectionFor(pickup.kind);
  if (!owner)
    return;
  auto previous = pickup.handle;
  syncItem(pickup, owner->pin.settings && !owner->pin.settings->enabled);
  // Individual rows can reuse the world pin instead of creating a legend icon.
  if (pickup.handle && pickup.handle != previous)
    registerLegendPin(pickup.handle, pickup.kind);
  if (!pickup.handle || !pool)
    return;
  auto style = owner->pin;
  style.filter = showPickup(path, pickup.setTitle) ? explorationFilter : 0;
  stylePin(pool, pickup.handle, style, &pickup.startupMask,
           previous != pickup.handle);
}
// The game reapplies its default palette after constructing legend blips.
// Refresh only the saved generation-tagged handles, never ordinary map pins.
void refreshLegendIcons(Word pool) {
  for (size_t i = 0; i < menu.size(); ++i) {
    auto icon = menu[i].owner->icon();
    if (auto h = legendHandles[i].load())
      stylePin(pool, h, icon);
    if (auto list = published[i].load())
      for (size_t j = 0; j < list->original.size(); ++j)
        if (auto h = list->details[j].legendHandle.load())
          stylePin(pool, h, icon);
  }
}
void refreshPickupRows() {
  std::array<std::vector<Row>, menu.size()> rows;
  for (const auto &item : items) {
    if (!item.setTitle || !item.label || !item.available)
      continue;
    auto i = menuIndex(item.setTitle);
    if (i != menu.size() && !menu[i].parent() &&
        item.kind == menu[i].owner->kind)
      rows[i].push_back({item.label, {}, item.pos});
  }
  for (size_t i = 0; i < rows.size(); ++i) {
    auto &next = rows[i];
    List *prev = published[i].load();
    if (next.empty()) {
      published[i].store(nullptr);
      continue;
    }
    if (prev && prev->original.size() == next.size() &&
        !memcmp(prev->original.data(), next.data(), next.size() * sizeof(Row)))
      continue;
    auto &list = *storage.emplace_back(std::make_unique<List>());
    list.original = next;
    list.rows = std::move(next);
    list.details = std::make_unique<Detail[]>(list.rows.size());
    for (size_t j = 0; j < list.rows.size(); ++j) {
      U label = list.rows[j].label;
      auto &d = list.details[j];
      d.owner = menu[i].owner;
      d.config = makeConfig(label, *d.owner, false);
      std::ranges::fill(d.parents.control, 0x80);
      d.parents.control[0] = label & 127;
      d.parents.slots[0] = {label, 0, 1, 1, &menu[i].title};
    }
    std::ranges::fill(list.group.control, 0x80);
    list.group.control[0] = menu[i].title & 127;
    U count = list.rows.size();
    list.group.slots[0] = {menu[i].title, 0, count, count, list.rows.data()};
    published[i].store(&list);
    report("pickup menu set=%08x rows=%u", menu[i].title, count);
  }
  for (const auto &item : items)
    if (item.setTitle && item.available)
      if (auto d = detail(item.label))
        d->handle.store(item.handle);
}
void logPickupMenu() {
  report("pickup location blips resolved=%u pending=%u", pickupBlips.load(),
         pendingBlips.load());
  report("pickup links parents=%u names=%u coords=%u legend styles=%u palette "
         "repairs=%u",
         parents.load(), names.load(), coords.load(), legendTints.load(),
         paletteRepairs.load());
  report("pickup menu builds=%u definitions=%u row lookups=%u", builds.load(),
         definitions.load(), queries.load());
}
void stagePickupMenu() {
  for (size_t i = 0; i < std::size(configs); ++i) {
    auto &group = configs[i];
    U key = menu[i].title;
    std::ranges::fill(group.control, 0x80);
    group.control[0] = key & 127;
    group.slots[0] = makeConfig(key, *menu[i].owner, menu[i].parent());
  }
  auto &h = host->hooks;
  auto hook = [&](Word offset, std::initializer_list<uint8_t> bytes, auto cb) {
    return h.stage_entry &&
           h.stage_entry(h.ctx, host->title_base + offset, bytes.begin(),
                         bytes.size(), cb, nullptr, offset, nullptr);
  };
  bool ready =
      h.stage_call &&
      hook(0x2b121f1, {0x41, 0x80, 0xe2, 0x7f, 0xc1, 0xe9, 0x07},
           configLookup) &&
      hook(0x2b15ad4, {0x89, 0xcf, 0xff, 0xc8, 0x80, 0xe2, 0x7f}, rowLookup) &&
      hook(0x2b16307, {0x41, 0xff, 0xc8, 0x41, 0x89, 0xc9, 0x89, 0xca},
           rowLookup) &&
      hook(0x2b16422, {0x89, 0xc8, 0x41, 0xff, 0xc9}, rowLookup) &&
      h.stage_call(h.ctx, host->title_base + 0x2b0f2f6,
                   host->title_base + 0x2b10500, extend, nullptr, 0, nullptr,
                   false);
  if (ready) {
    auto callHook = [&](Word site, Word target, pengvin_hook_callback_fn cb) {
      return h.stage_call(h.ctx, host->title_base + site,
                          host->title_base + target, cb, nullptr, site, nullptr,
                          true);
    };
    bool blip = callHook(0x3ce31fe, 0x2f6a610, locationBlip);
    report("pickup location blip hook=%d", blip);
    bool tint = hook(0x2b1be5c, {0x8b, 0xaf, 0x40, 1, 0, 0}, legendIcon);
    bool palette =
        tint && hook(0x2a74000, {0x48, 0x8b, 0x84, 0x24, 0xf8, 0, 0, 0},
                     applyLegendColours);
    report("Legend palette hook=%d", palette);
    bool path = hook(0x2b1ad47, {0x89, 0xfa, 0x41, 0xff, 0xc8}, parentLookup);
    bool reverse =
        hook(0x2b1bef2, {0x89, 0xc8, 0x41, 0xff, 0xc9}, parentLookup);
    bool fallbackIcon = callHook(0x2b1bdff, 0x2b14cf0, pickupConfig);
    bool title = callHook(0x3e94a68, 0x2b14cf0, pickupConfig);
    bool pos = callHook(0x3cd2450, 0x3ce1e70, pickupCoords);
    report("pickup hooks tint=%d fallback=%d path=%d reverse=%d title=%d "
           "pos=%d",
           tint, fallbackIcon, path, reverse, title, pos);
  }
  logLine(ready ? "Pickup legend staged" : "Pickup legend unavailable");
}
} // namespace guide
