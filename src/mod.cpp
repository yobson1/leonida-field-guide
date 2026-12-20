#include "card_menu.hpp"
#include "legend.hpp"
#include "registry.hpp"

namespace guide {
size_t cursor = 0;
bool resetPending = false;
void tick(uintptr_t, U frame, double, bool ready) {
  if (!ready) {
    if (host->natives.on_script_thread())
      probeMetadata(false);
    stage("waiting for player");
    resetPending = true;
    return;
  }
  if (!host->natives.on_script_thread()) {
    stage("waiting for script thread");
    return;
  }
  static bool checked = false;
  if (!checked) {
    const std::array<uint8_t, 7> expected = {0x48, 0x8b, 5, 0x6a,
                                             0x6f, 0x87, 8};
    if (readAt<std::array<uint8_t, 7>>(host->title_base + 0x154f347) !=
        expected) {
      stage("unsupported collectible lookup signature");
      return;
    }
    checked = true;
  }
  auto manager = readAt<Word>(host->title_base + 0x9dc62b8);
  if (!manager) {
    stage("waiting for collectible manager");
    return;
  }
  auto table = readAt<Table>(manager + 0x48);
  if (!table.buckets || !table.count || table.count > 131072) {
    stage("waiting for collectible table");
    return;
  }
  if (resetPending || table.buckets != current.buckets ||
      table.count != current.count) {
    for (auto &item : items)
      syncItem(item, true);
    items.clear();
    refreshCardRows();
    bucket = cursor = 0;
    current = table;
    audit.start();
    resetPending = false;
  }
  if (bucket < table.count)
    scan(table);
  else
    audit.inspectLocations();
  // The pause menu caches its children when it opens. Publish card rows
  // as soon as the collectible registry is ready, independently of the
  // much slower native location scan and fallback grace period.
  if (bucket < table.count)
    return;
  probeMetadata(true);
  const bool pollCards = frame % 15 == 0 || !audit.cards.searches;
  if (pollCards) {
    audit.cards.publishMetadata();
    audit.cards.poll();
  }
  // The legend selection changes while gameplay is paused. Refresh cards
  // immediately on tab changes instead of waiting for a full registry pass.
  static LegendPath previous{};
  LegendPath path{};
  auto selection = readAt<Word>(host->title_base + 0x98f8058);
  U count = readAt<U>(host->title_base + 0x98f8054);
  if (selection && count)
    host->memory.read(selection, reinterpret_cast<uint8_t *>(path.data()),
                      std::min<U>(count, path.size()) * sizeof(U));
  Word pool = readAt<Word>(host->title_base + 0x7bc6828);
  bool changed = path != previous;
  if (changed || pollCards) {
    if (changed)
      report("legend path depth=%u root=%08x category=%08x child=%08x", count,
             path[0], path[1], path[2]);
    previous = path;
    for (auto &item : items)
      if (item.kind == Card)
        syncCard(item, pool, path);
    refreshCardRows();
    refreshLegendIcons(pool);
  }
  if (!audit.done)
    return;
  // Give the native map manager time to build its own pins before fallback.
  if (staged && audit.age++ < 300)
    return;
  if (frame % 900 == 0 || audit.age == 301) {
    audit.logExploration();
    logCardMenu();
    report("pin zoom overrides=%u", pinZoomOverrides.load());
    report("cards placement matches=%u pool scans=%u located=%u",
           audit.cards.checked, audit.cards.searches, audit.cards.located);
    report("exploration tint changes=%u sort rows=%u scanned moved=%u",
           tinted.load(), sortedRows.load(), demoted.load());
    U managed = 0;
    for (auto &item : items)
      if (item.locationStyle && gamePin(item))
        managed++;
    report("locations=%zu map flag overrides=%u rule selections=%u game "
           "pins=%u fallback "
           "creates=%u removed=%u failed=%u named=%u",
           items.size(), revealed.load(), selected.load(), managed,
           audit.created, audit.removed, audit.failures, audit.named);
  }
  // Photo pins have no legend branch yet. Keep them on the overview,
  // outside WAiNK and other unrelated category filters.
  if (changed || frame % 15 == 0)
    for (auto &item : items)
      if (item.photoTitle)
        syncItem(item, false, pool, !path[1]);
  if (frame % 3 == 0)
    for (size_t i = 0; i < items.size() && i < 12; i++) {
      if (items[cursor].kind != Card && !items[cursor].photoTitle)
        syncItem(items[cursor], false, pool);
      cursor = (cursor + 1) % items.size();
    }
}

} // namespace guide
extern "C" [[gnu::visibility("default")]] bool
pengvin_mod_entry(const pengvin_host_api_t *api, pengvin_mod_callbacks_t *cb) {
  using namespace guide;
  if (!api || !cb || api->abi_version != PENGVIN_MOD_ABI_VERSION ||
      api->size < sizeof(*api) || cb->size < sizeof(*cb))
    return false;
  host = api;
  logLine("Leonida Field Guide " GUIDE_VERSION " loaded");
  staged =
      api->hooks.stage_call &&
      api->hooks.stage_call(api->hooks.ctx, api->title_base + 0x80eeb4,
                            api->title_base + 0x55b8f30, nullptr,
                            displayLocations, api->title_base, nullptr, false);
  logLine(staged ? "Map refresh hook staged"
                 : "Map refresh hook unavailable; named coordinate pins only");
  auto code = readAt<std::array<uint8_t, sizeof selectorCode>>(api->title_base +
                                                               0x2f06c60);
  bool rule = api->hooks.stage_entry &&
              memcmp(code.data(), selectorCode, sizeof selectorCode) == 0 &&
              api->hooks.stage_entry(
                  api->hooks.ctx, api->title_base + 0x2f06c60, selectorCode, 10,
                  selectLocationRule, nullptr, api->title_base, nullptr);
  logLine(rule ? "Map rule selector staged" : "Map rule selector unavailable");
  staged |= rule;
  constexpr std::array<uint8_t, 8> sortPrefix = {0x4c, 0x89, 0xf1, 0x48,
                                                 0x89, 0xda, 0x89, 0xc5};
  bool order =
      staged && api->hooks.stage_call &&
      readAt<uint16_t>(api->title_base + 0x2b1689e) == 0x2889 &&
      readAt<std::array<uint8_t, 8>>(api->title_base + 0x2b1688b) ==
          sortPrefix &&
      api->hooks.stage_call(api->hooks.ctx, api->title_base + 0x2b16893,
                            api->title_base + 0x2b17d40, sortLegend, nullptr,
                            api->title_base, nullptr, false);
  logLine(order ? "Exploration sort staged" : "Exploration sort unavailable");
  // vmulss xmm0,xmm0,[r14+20h] then vmovss [r14+20h],xmm0
  constexpr uint8_t drawScale[] = {0xc4, 0xc1, 0x7a, 0x59, 0x46, 0x20,
                                   0xc4, 0xc1, 0x7a, 0x11, 0x46, 0x20};
  Word draw = api->title_base + 0x2a5e51d;
  bool zoom =
      api->hooks.stage_entry &&
      readAt<U>(draw + sizeof drawScale) == 0x75ed8440 &&
      api->hooks.stage_entry(api->hooks.ctx, draw, drawScale, sizeof drawScale,
                             fullPinIcon, nullptr, 0, nullptr);
  logLine(zoom ? "Pin zoom hook staged" : "Pin zoom hook unavailable");
  stageCardMenu();
  cb->tick = tick;
  return true;
}
