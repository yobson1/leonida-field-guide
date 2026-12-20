#include "card_keys.hpp"
#include "card_menu.hpp"
#include "interior.hpp"
#include "registry.hpp"
#include <algorithm>

namespace guide {
namespace {
// 1.0.2.1 metadata consumer at 0x6d29f4 uses a private four-byte
// streaming reference. Only release the reference acquired here.
using Request = void(__attribute__((ms_abi)) *)(U *, U, uint16_t);
using Release = void(__attribute__((ms_abi)) *)(U *);
using Loaded = bool(__attribute__((ms_abi)) *)(U);
constexpr U empty = 0x0fffffff;
struct Slot {
  Word resource;
  U name, reserved;
};
struct MapSlot {
  Word resource, counts, descriptor, name;
  U flags, state, kind, area;
};
struct Placement {
  Word instance;
  U pickup;
  std::byte pad[36];
  Position pos;
  Word extra[2];
};
static_assert(sizeof(Placement) == 80 && offsetof(Placement, pos) == 48);
struct Pending {
  U ref = empty, index = 0, name = 0, ticks = 0;
  Word slot = 0;
};
struct Survey {
  std::array<Pending, 4> pending{};
  std::unordered_map<U, Position> positions;
  Word pool = 0;
  std::vector<U> maps;
  bool mapPhase = false;
  U pages = 0, unresolved = 0;
  U first = 0, next = 0, end = 0, completed = 0, failed = 0, duplicates = 0;
  bool started = false, done = false;
} survey;

bool inspect(Word resource, U name) {
  Word page = readAt<Word>(resource + (survey.mapPhase ? 56 : 16));
  if (!page || readAt<U>(page + 16) != 0x50524430)
    return false;
  auto count = readAt<uint16_t>(page + 72);
  auto blocks = readAt<Word>(page + 56);
  if (!blocks || !count || count > 512)
    return false;
  Interior interior;
  if (survey.mapPhase) {
    for (U j = 0; j < count; ++j)
      interior.add(readAt<Block>(blocks + j * sizeof(Block)));
  }
  for (U j = 0; j < count; ++j) {
    auto block = readAt<Block>(blocks + j * sizeof(Block));
    if (block.type != 0x12b53255 || !block.data || block.bytes % 80 ||
        block.bytes > 4000000)
      continue;
    if (survey.mapPhase)
      ++survey.pages;
    std::array<Placement, 128> batch;
    for (U offset = 0; offset < block.bytes; offset += sizeof(batch)) {
      U bytes = std::min<U>(sizeof(batch), block.bytes - offset);
      if (!host->memory.read(block.data + offset,
                             reinterpret_cast<uint8_t *>(batch.data()), bytes))
        return false;
      for (U k = 0; k < bytes / sizeof(Placement); ++k) {
        auto &record = batch[k];
        auto key = std::ranges::lower_bound(cardKeys, record.pickup, {},
                                            &CardKey::pickup);
        if (key == std::end(cardKeys) || key->pickup != record.pickup)
          continue;
        auto pos = record.pos;
        if (survey.mapPhase) {
          auto world =
              interior.world(block.data + offset + k * sizeof(Placement), pos);
          if (!world) {
            ++survey.unresolved;
            report("interior unresolved slot=%u item=%08x local=%.3f %.3f %.3f",
                   name, key->id, pos.x, pos.y, pos.z);
            continue;
          }
          pos = *world;
          report("interior slot=%u item=%08x xyz=%.3f %.3f %.3f", name, key->id,
                 pos.x, pos.y, pos.z);
        }
        if (!(fabs(pos.x) < 50000 && fabs(pos.y) < 50000 &&
              fabs(pos.z) < 5000 && fabs(pos.x) + fabs(pos.y) > 1))
          continue;
        pos.w = 0;
        bool added = survey.positions.emplace(key->id, pos).second;
        if (!added)
          ++survey.duplicates;
        report("metadata region=%08x item=%08x xyz=%.6f %.6f %.6f duplicate=%d",
               name, key->id, pos.x, pos.y, pos.z, !added);
      }
    }
  }
  return true;
}
bool startMaps(Word base) {
  Word store = readAt<Word>(base + 0x764aa10 + 73 * 8);
  if (store != base + 0xa024230 || readAt<U>(store + 48) != 73 ||
      readAt<U>(store + 64) != sizeof(MapSlot))
    return false;
  Word pool = readAt<Word>(store + 56);
  U count = readAt<U>(store + 72), first = readAt<U>(store + 8);
  if (!pool || count != 166070 || first >= empty - count ||
      readAt<MapSlot>(pool + 33785 * sizeof(MapSlot)).name !=
          0x850a5320b50e2d5ULL)
    return false;
  std::array<MapSlot, 256> batch;
  for (U i = 0; i < count; i += batch.size()) {
    U n = std::min<U>(batch.size(), count - i);
    if (!host->memory.read(pool + i * sizeof(MapSlot),
                           reinterpret_cast<uint8_t *>(batch.data()),
                           n * sizeof(MapSlot)))
      return false;
    for (U j = 0; j < n; ++j)
      if ((batch[j].kind & 8) && (batch[j].state & 0x8000000) && batch[j].name)
        survey.maps.push_back(i + j);
  }
  if (survey.maps.empty() || survey.maps.size() > 3000)
    return false;
  survey.mapPhase = true;
  survey.pool = pool;
  survey.first = first;
  survey.completed = survey.failed = survey.next = 0;
  survey.end = survey.maps.size();
  report("interior survey candidates=%u", survey.end);
  return true;
}
void start(Word base) {
  survey.started = true;
  constexpr std::array<uint8_t, 16> expected = {
      0xba, 0xff, 0xff, 0xff, 0x0f, 0x45, 0x31, 0xc0,
      0xe9, 3,    0,    0,    0,    0xcc, 0xcc, 0xcc};
  Word store = readAt<Word>(base + 0x764aa10 + 11 * 8);
  if (store != base + 0xabcc4b8 || readAt<U>(store + 0x30) != 11 ||
      readAt<U>(store + 0x40) != sizeof(Slot) ||
      readAt<std::array<uint8_t, 16>>(base + 0x4fefc30) != expected ||
      readAt<Word>(base + 0x4fefc40) != 0x8348535557565641ULL ||
      readAt<Word>(base + 0x4e51f40) != 0xe8ce8920ec834856ULL) {
    logLine("metadata probe skipped: build mismatch");
    return;
  }
  // This build registers the placement regions in the last sorted run.
  // Verify both boundaries and known regions before requesting anything.
  auto count = readAt<U>(store + 72);
  auto pool = readAt<Word>(store + 56);
  auto first = readAt<U>(store + 8);
  if (!pool || count != 47627 || count > readAt<U>(store + 16) ||
      first >= empty - count)
    return;
  auto name = [&](U i) { return readAt<U>(pool + i * sizeof(Slot) + 8); };
  if (name(46627) != 0x48f8ae || name(46675) != 0xe1158d8 ||
      name(46818) != 0x39d23645 || name(47482) != 0xd9c957de ||
      name(47626) == 0)
    return;
  survey.pool = pool;
  survey.first = first;
  survey.next = 46627;
  survey.end = count;
  report("metadata survey regions=%u", count - survey.next);
}
} // namespace
void probeMetadata(bool ready) {
  auto base = host->title_base;
  if (!survey.started && ready)
    start(base);
  if (!survey.pool || survey.done)
    return;
  for (auto &p : survey.pending) {
    if (p.ref != empty) {
      bool loaded =
          ready && reinterpret_cast<Loaded>(base + 0x4e51f40)(p.index);
      auto slot = readAt<Slot>(p.slot);
      bool inspected = loaded && (survey.mapPhase || slot.name == p.name) &&
                       slot.resource && inspect(slot.resource, p.name);
      if (!inspected && ready && ++p.ticks < 120)
        continue;
      reinterpret_cast<Release>(base + 0x4fefc30)(&p.ref);
      if (p.ref != empty) {
        logLine("metadata release failed");
        survey.next = survey.end;
        continue;
      }
      if (!inspected)
        ++survey.failed;
      ++survey.completed;
      if (survey.completed % 50 == 0)
        report("metadata progress=%u unique=%zu duplicates=%u failed=%u",
               survey.completed, survey.positions.size(), survey.duplicates,
               survey.failed);
    }
    if (!ready || survey.next == survey.end)
      continue;
    U i = survey.next++;
    if (survey.mapPhase)
      i = survey.maps[i];
    p = {empty, survey.first + i, 0, 0,
         survey.pool + i * (survey.mapPhase ? sizeof(MapSlot) : sizeof(Slot))};
    p.name = survey.mapPhase ? i : readAt<U>(p.slot + 8);
    if (!p.name) {
      ++survey.failed;
      continue;
    }
    reinterpret_cast<Request>(base + 0x4fefc40)(&p.ref, p.index, 0x10);
    if (p.ref == empty)
      ++survey.failed;
  }
  if (survey.next == survey.end &&
      std::ranges::all_of(survey.pending,
                          [](auto &p) { return p.ref == empty; })) {

    report("metadata complete unique=%zu duplicates=%u failed=%u",
           survey.positions.size(), survey.duplicates, survey.failed);
    if (survey.mapPhase)
      report("interior complete blocks=%u unresolved=%u", survey.pages,
             survey.unresolved);
    survey.done = survey.mapPhase || !ready || !startMaps(base);
  }
}

void CardTracker::publishMetadata() {
  for (size_t group = 0; group < sets.size(); ++group)
    for (auto &card : sets[group]) {
      if (card.located)
        continue;
      auto match = survey.positions.find(card.id);
      if (match == survey.positions.end())
        continue;
      U found;
      if (!call(FOUND, {card.id}, found))
        continue;
      card.located = true;
      if (found)
        continue;
      items.push_back({card.id, Card, match->second, 0, 0, card.label});
      items.back().setTitle = setTitles[group];
      ++located;
    }
}
} // namespace guide
