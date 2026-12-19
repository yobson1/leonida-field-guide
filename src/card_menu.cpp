#include "card_menu.hpp"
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
MenuNode roots[10], sections[3], collectors[3], sets[setTitles.size()];
struct Config {
  U key, pad, flags, label, sprite, style, unused, rule;
  U extra[6];
};
struct alignas(16) ConfigGroup {
  uint8_t control[16];
  Config slots[16];
};
static_assert(sizeof(ConfigGroup) == 0x390);
ConfigGroup configs[1 + setTitles.size()];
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
  sections[1].children = {3, 3, collectors};
  collectors[2] = {cardsTitle, 0, {std::size(sets), std::size(sets), sets}, {}};
  for (size_t i = 0; i < std::size(sets); ++i)
    sets[i].key = setTitles[i];
  r->rdx = reinterpret_cast<Word>(&layout);
  ++builds;
}

// Direct just the custom key's lookup to a private, single-group hash
// table. The game's own constructor still builds the runtime category.
void configLookup(uintptr_t, pengvin_regs_t *r) {
  U key = r->r9;
  auto it = std::ranges::find(setTitles, key);
  if (it == setTitles.end() && key != cardsTitle)
    return;
  auto index = key == cardsTitle ? 0 : 1 + (it - setTitles.begin());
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
// The navigation index maps its ID back to its parent, and the icon index
// maps it to the live blip. Never insert mod pointers in game-owned tables.
struct alignas(16) IconGroup {
  uint8_t control[16];
  struct {
    U key, handle;
  } slots[16];
};
static_assert(sizeof(IconGroup) == 0x90);
struct Detail {
  Config config{};
  RowGroup parents{};
  std::atomic<U> handle{};
};
struct List {
  RowGroup group{};
  std::vector<Row> rows, original;
  std::unique_ptr<Detail[]> details;
};
// Readers can retain the array while sorting. Publish complete, stable
// lists and retain previous versions for the menu's lifetime.
std::atomic<List *> published[setTitles.size()]{};
std::vector<std::unique_ptr<List>> storage;
std::atomic<U> icons{}, parents{}, names{}, coords{}, legendTints{};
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
void iconLookup(uintptr_t, pengvin_regs_t *r) {
  auto d = detail(r->rdi);
  if (!d)
    return;
  U handle = d->handle.load();
  if (!handle)
    return;
  // This lookup consumes the bucket immediately and returns only the handle.
  thread_local IconGroup group{};
  std::ranges::fill(group.control, 0x80);
  group.control[0] = r->rdi & 127;
  group.slots[0] = {U(r->rdi), handle};
  r->rax = Word(&group);
  r->rdx = 1;
  ++icons;
}
std::array<std::atomic<U>, setTitles.size() + 1> legendHandles{};
void legendIcon(uintptr_t, pengvin_regs_t *r) {
  U key = readAt<U>(r->rsi);
  auto it = std::ranges::find(setTitles, key);
  if (key != cardsTitle && it == setTitles.end() && !detail(key))
    return;
  U handle = readAt<U>(r->rdi + 0x140);
  if (key == cardsTitle || it != setTitles.end())
    legendHandles[key == cardsTitle ? 0 : 1 + (it - setTitles.begin())].store(
        handle);
  stylePin(readAt<Word>(host->title_base + 0x7bc6828), handle, cardLegendIcon);
  ++legendTints;
}
// PengVIn skippable calls use zero to run the original function.
// The map script resolves individual location rows via 3ce31f0, passing
// the row key by address. Return the existing named coordinate pin only for
// active card rows. A zero result lets PengVIn run the original lookup.
std::atomic<U> cardBlips{}, pendingBlips{};
void locationBlip(uintptr_t, pengvin_regs_t *r) {
  r->rax = 0;
  if (!r->rcx)
    return;
  U key;
  memcpy(&key, reinterpret_cast<const void *>(r->rcx), sizeof key);
  if (auto d = detail(key)) {
    r->rax = d->handle.load();
    if (r->rax)
      ++cardBlips;
    else
      ++pendingBlips;
  }
}
void cardConfig(uintptr_t, pengvin_regs_t *r) {
  auto d = detail(r->rcx);
  r->rax = d ? Word(&d->config.flags) : 0;
  if (d)
    ++names;
}
void cardCoords(uintptr_t, pengvin_regs_t *r) {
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
  auto it = std::ranges::find(setTitles, U(r->rcx));
  if (it == setTitles.end())
    return;
  auto list = published[it - setTitles.begin()].load();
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
// The game reapplies its default palette after constructing legend blips.
// Refresh only the saved generation-tagged handles, never ordinary map pins.
void refreshLegendIcons(Word pool) {
  for (auto &entry : legendHandles)
    if (auto h = entry.load())
      stylePin(pool, h, cardLegendIcon);
}
void refreshCardRows() {
  std::array<std::vector<Row>, setTitles.size()> rows;
  for (const auto &item : items) {
    if (item.kind != Card || !item.label || !item.available)
      continue;
    auto it = std::ranges::find(setTitles, item.setTitle);
    if (it != setTitles.end())
      rows[it - setTitles.begin()].push_back({item.label, {}, item.pos});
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
      d.config = {label,
                  0,
                  8,
                  label,
                  cardLegendIcon.sprite,
                  cardLegendIcon.style,
                  0,
                  0xe145e453,
                  {}};
      std::ranges::fill(d.parents.control, 0x80);
      d.parents.control[0] = label & 127;
      d.parents.slots[0] = {label, 0, 1, 1, &setTitles[i]};
    }
    std::ranges::fill(list.group.control, 0x80);
    list.group.control[0] = setTitles[i] & 127;
    U count = list.rows.size();
    list.group.slots[0] = {setTitles[i], 0, count, count, list.rows.data()};
    published[i].store(&list);
    report("card menu set=%08x rows=%u", setTitles[i], count);
  }
  for (const auto &item : items)
    if (item.kind == Card && item.available)
      if (auto d = detail(item.label))
        d->handle.store(item.handle);
}
void logCardMenu() {
  report("card location blips resolved=%u pending=%u", cardBlips.load(),
         pendingBlips.load());
  report("card links parents=%u icons=%u names=%u coords=%u legend styles=%u",
         parents.load(), icons.load(), names.load(), coords.load(),
         legendTints.load());
  report("card menu builds=%u definitions=%u row lookups=%u", builds.load(),
         definitions.load(), queries.load());
}
void stageCardMenu() {
  for (size_t i = 0; i < std::size(configs); ++i) {
    auto &group = configs[i];
    U key = i ? setTitles[i - 1] : cardsTitle;
    std::ranges::fill(group.control, 0x80);
    group.control[0] = key & 127;
    group.slots[0] = {key,
                      0,
                      i ? 8u : 16u,
                      key,
                      cardLegendIcon.sprite,
                      cardLegendIcon.style,
                      0,
                      0xe145e453,
                      {}};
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
    report("card location blip hook=%d", blip);
    bool tint = hook(0x2b1be5c, {0x8b, 0xaf, 0x40, 1, 0, 0}, legendIcon);
    bool icon =
        hook(0x2b1bd55, {0x89, 0xf9, 0xff, 0xca, 0x41, 0x80, 0xe0, 0x7f},
             iconLookup);
    bool path = hook(0x2b1ad47, {0x89, 0xfa, 0x41, 0xff, 0xc8}, parentLookup);
    bool reverse =
        hook(0x2b1bef2, {0x89, 0xc8, 0x41, 0xff, 0xc9}, parentLookup);
    bool fallbackIcon = callHook(0x2b1bdff, 0x2b14cf0, cardConfig);
    bool title = callHook(0x3e94a68, 0x2b14cf0, cardConfig);
    bool pos = callHook(0x3cd2450, 0x3ce1e70, cardCoords);
    report("card hooks tint=%d icon=%d fallback=%d path=%d reverse=%d title=%d "
           "pos=%d",
           tint, icon, fallbackIcon, path, reverse, title, pos);
  }
  logLine(ready ? "Card legend staged" : "Card legend unavailable");
}
} // namespace guide
