#include "collections.hpp"
#include "interior.hpp"
#include "registry.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <span>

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
  U count, capacity;
  Word attachments;
};
static_assert(sizeof(Placement) == 80 && offsetof(Placement, pos) == 48);
struct Pending {
  U ref = empty, index = 0, name = 0, ticks = 0;
  Word slot = 0;
};
struct Survey {
  std::array<Pending, 24> pending{};
  std::unordered_map<U, Position> positions;
  std::unordered_map<U, Position> attached;
  Word pool = 0;
  std::vector<U> maps;
  bool mapPhase = false, retrying = false;
  std::vector<U> retrySlots;
  U stateTwo = 0, shelfStart = 0, stalls = 0;
  U lastLogged = empty;
  U pages = 0, unresolved = 0;
  U first = 0, next = 0, end = 0, completed = 0, failed = 0, duplicates = 0;
  bool started = false, done = false;
} survey;

// Optional diagnostic labels only. Coordinates and progress always come from
// the game.
std::unordered_map<U, std::string> labels;
void loadLabels() {
  if (!host->data_dir.len)
    return;
  std::filesystem::path dir(
      std::string((const char *)host->data_dir.data, host->data_dir.len));
  std::ifstream in(dir / "scan-names.tsv");
  U id;
  std::string name;
  while (in >> std::hex >> id && in.get() == '\t' && std::getline(in, name))
    if (!name.empty() && name.size() <= 160)
      labels.emplace(id, name);
}
const char *categoryName(U category) {
  switch (category) {
  case 0x364e85a0:
    return "Meteorite";
  case 0x6f99fad6:
    return "Meteorite or related item";
  case 0x66d7b9dd:
    return "Cocaine Flamingo";
  case 0x2f6d591b:
    return "Gold Doubloon";
  case 0x9050ff59:
    return "Watch";
  case 0x6affc74a:
  case 0x57361fb7:
  case 0x40f3f333:
  case 0x9cae2aaa:
  case 0x597a243f:
    return "Kenton wreck";
  case 0xcd246fcf:
    return "Ocio wreck";
  default:
    return "Unidentified";
  }
}
const char *itemName(U id) {
  if (auto it = labels.find(id); it != labels.end())
    return it->second.c_str();
  if (isPickupId(id))
    return "Collectible Card";
  auto it = audit.collectibleCategories.find(id);
  return it == audit.collectibleCategories.end() ? "Unidentified"
                                                 : categoryName(it->second);
}
// Shared pickup models carry the collectible ID on a typed placement
// attachment. Never assume a fixed position in the attachment array.
U attachedId(const Placement &record) {
  if (!record.attachments || record.count > record.capacity ||
      record.capacity > 32)
    return 0;
  for (U i = 0; i < record.count; ++i) {
    auto field = readAt<Word>(record.attachments + 8 * i);
    if (field && readAt<Word>(field) == host->title_base + 0x63fea00)
      return readAt<U>(field + 32);
  }
  return 0;
}
void logAttached(U id, Word source, Position pos, const char *origin) {
  auto it = audit.collectibleCategories.find(id);
  if (it == audit.collectibleCategories.end())
    return;
  bool added = survey.attached.emplace(id, pos).second;
  report("attachment %s source=%016lx category=%08x item=%08x xyz=%.6f %.6f "
         "%.6f duplicate=%d name=%s",
         origin, source, it->second, id, pos.x, pos.y, pos.z, !added,
         itemName(id));
}
// Streaming workers copy pickup groups before the source page is discarded.
// Keep copies only. The script thread owns the survey and does all logging.
struct ShelfHit {
  U id;
  Word parent;
  bool attached;
  Position pos;
};
std::mutex hitLock;
std::vector<ShelfHit> hits;
std::atomic<U> groupsSeen{}, placementsSeen{}, pickupMatches{};
bool shelfHook = false;
void copyGroup(uintptr_t base, pengvin_regs_t *regs) {
  Word parent = regs->r15;
  if (readAt<Word>(parent) != base + 0x655c560 ||
      readAt<Word>(regs->rdx) != base + 0x655c4f0)
    return;
  auto count = readAt<U>(regs->rdx + 44);
  auto data = readAt<Word>(regs->rdx + 48);
  if (!data || count > 1024)
    return;
  ++groupsSeen;
  placementsSeen += count;
  for (U i = 0; i < count; ++i) {
    auto record = readAt<Placement>(data + i * sizeof(Placement));
    auto key = findPickup(record.pickup);
    U item = key ? key->id : attachedId(record);
    if (!item)
      continue;
    ++pickupMatches;
    auto pos = shelfWorld(readAt<Position>(parent + 56),
                          readAt<Position>(parent + 16), record.pos);
    if (!pos)
      continue;
    auto id = readAt<Word>(parent + 8);
    std::lock_guard guard(hitLock);
    hits.push_back({item, id, !key, *pos});
  }
}
void drainHits() {
  std::vector<ShelfHit> pending;
  {
    std::lock_guard guard(hitLock);
    pending.swap(hits);
  }
  for (auto [id, parent, attached, pos] : pending) {
    if (attached) {
      logAttached(id, parent, pos, "shelf");
      continue;
    }
    bool added = survey.positions.emplace(id, pos).second;
    report(
        "shelf parent=%016lx item=%08x xyz=%.6f %.6f %.6f duplicate=%d name=%s",
        parent, id, pos.x, pos.y, pos.z, !added, itemName(id));
  }
}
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
        auto key = findPickup(record.pickup);
        U item = key ? key->id : attachedId(record);
        if (!item || (!key && !audit.collectibleCategories.contains(item)))
          continue;
        auto pos = record.pos;
        if (survey.mapPhase) {
          auto world =
              interior.world(block.data + offset + k * sizeof(Placement), pos);
          if (!world) {
            ++survey.unresolved;
            report("interior layout slot=%u entities=%u rooms=%u groups=%u "
                   "objects=%u matrices=%u",
                   name, interior.entities, interior.rooms.bytes,
                   interior.groups.bytes, interior.objects.bytes,
                   interior.matrices.bytes);
            report("interior unresolved slot=%u item=%08x local=%.3f %.3f %.3f "
                   "name=%s",
                   name, item, pos.x, pos.y, pos.z, itemName(item));
            continue;
          }
          pos = *world;
          report("interior slot=%u item=%08x xyz=%.3f %.3f %.3f name=%s", name,
                 item, pos.x, pos.y, pos.z, itemName(item));
        }
        if (!(fabs(pos.x) < 50000 && fabs(pos.y) < 50000 &&
              fabs(pos.z) < 5000 && fabs(pos.x) + fabs(pos.y) > 1))
          continue;
        pos.w = 0;
        if (!key) {
          logAttached(item, name, pos, survey.mapPhase ? "interior" : "region");
          continue;
        }
        bool added = survey.positions.emplace(key->id, pos).second;
        if (!added)
          ++survey.duplicates;
        report("metadata region=%08x item=%08x xyz=%.6f %.6f %.6f duplicate=%d "
               "name=%s",
               name, key->id, pos.x, pos.y, pos.z, !added, itemName(item));
      }
    }
  }
  return true;
}
std::filesystem::path checkpoint() {
  return std::filesystem::path(std::string((const char *)host->data_dir.data,
                                           host->data_dir.len)) /
         "card-scan.resume";
}
void saveProgress() {
  if (!host->data_dir.len)
    return;
  auto path = checkpoint();
  auto temp = path.string() + ".tmp";
  std::ofstream out(temp);
  out << survey.end << ' ' << survey.next << ' ' << survey.maps[survey.next]
      << ' ' << survey.retrySlots.size() << ' ' << survey.positions.size()
      << '\n';
  for (auto slot : survey.retrySlots)
    out << slot << '\n';
  for (auto &entry : survey.positions)
    out << entry.first << '\n';
  // Keep the exact remaining set, including checkpoints from earlier scan
  // orders.
  for (U i = survey.next; i < survey.end; ++i)
    out << survey.maps[i] << '\n';
  out.close();
  std::error_code ec;
  if (out)
    std::filesystem::rename(temp, path, ec);
  if (!out || ec)
    logLine("metadata checkpoint write failed");
  else
    report("metadata saved at %u, restart to resume", survey.next);
}
void resumeProgress() {
  if (!host->data_dir.len)
    return;
  std::ifstream in(checkpoint());
  U end, next, slot, retries, count;
  if (!(in >> end >> next >> slot >> retries >> count) || end != survey.end ||
      next >= end || retries > next || count > pickupCount)
    return;
  std::vector<U> retry(retries), ids(count);
  for (auto &i : retry)
    if (!(in >> i) || !std::ranges::contains(survey.maps, i))
      return;
  for (auto &id : ids)
    if (!(in >> id) || !isPickupId(id))
      return;
  // Older checkpoints only stored a cursor into the original order.
  auto tail = std::span(survey.maps).subspan(next);
  in >> std::ws;
  if (in.eof()) {
    if (tail.front() != slot)
      return;
  } else {
    std::vector<U> remaining(tail.size());
    for (auto &i : remaining)
      if (!(in >> i))
        return;
    if (remaining.front() != slot)
      return;
    // The completed prefix may also have been reordered. Validate the
    // remaining set against the full list, then reconstruct the prefix.
    auto sorted = remaining;
    std::ranges::sort(sorted);
    if (std::ranges::adjacent_find(sorted) != sorted.end())
      return;
    auto reordered = survey.maps;
    auto first = std::remove_if(reordered.begin(), reordered.end(), [&](U i) {
      return std::ranges::binary_search(sorted, i);
    });
    if (first != reordered.begin() + next)
      return;
    // The shelf pass follows the store order, including on legacy resumes.
    if (next >= survey.shelfStart)
      std::ranges::sort(remaining);
    std::ranges::copy(remaining, first);
    survey.maps.swap(reordered);
  }
  // Only membership is needed for duplicate accounting. Coordinates stay in the
  // log.
  for (auto id : ids)
    survey.positions.try_emplace(id);
  survey.retrySlots = std::move(retry);
  survey.completed = survey.next = next;
  report("metadata resumed at %u remaining=%u retries=%u unique=%zu", next,
         end - next, retries, survey.positions.size());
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
  std::vector<U> shelves;
  const bool scanShelves =
      shelfHook && readAt<MapSlot>(pool + 29756 * sizeof(MapSlot)).name ==
                       0x1c3ae56f5caf2d25ULL;
  for (U i = 0; i < count; i += batch.size()) {
    U n = std::min<U>(batch.size(), count - i);
    if (!host->memory.read(pool + i * sizeof(MapSlot),
                           reinterpret_cast<uint8_t *>(batch.data()),
                           n * sizeof(MapSlot)))
      return false;
    for (U j = 0; j < n; ++j) {
      const auto &slot = batch[j];
      if (!slot.name)
        continue;
      if ((slot.kind & 8) && (slot.state & 0x8000000))
        survey.maps.push_back(i + j);
      else if (scanShelves && slot.kind == 1)
        shelves.push_back(i + j);
    }
  }
  survey.shelfStart = survey.maps.size();
  survey.maps.append_range(shelves);
  if (survey.maps.empty() || survey.maps.size() > 18000)
    return false;
  survey.mapPhase = true;
  survey.pool = pool;
  survey.first = first;
  survey.completed = survey.failed = survey.next = 0;
  survey.end = survey.maps.size();
  report("interior survey candidates=%u", survey.end);
  resumeProgress();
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
  if (host->data_dir.len && std::ifstream(checkpoint())) {
    if (startMaps(base) && survey.next)
      return;
    survey = Survey{};
    survey.started = true;
  }
  survey.pool = pool;
  survey.first = first;
  survey.next = 46627;
  survey.end = count;
  report("metadata survey regions=%u", count - survey.next);
}
// This store retains up to 64 objects per sampled area after the map
// reference is released. Let the title allocate and own the larger pool
// from construction. Never resize a live pool or destroy its objects.
void sizeScanPool(uintptr_t, pengvin_regs_t *regs) {
  if (regs->rdx == 5500 && regs->r8 == 24)
    regs->rdx = 60000;
}
} // namespace
void stageShelfScan() {
  const auto base = host->title_base;
  constexpr std::array<uint8_t, 11> setup = {0x48, 0x89, 0xf1, 0x89, 0xc2, 0x41,
                                             0xb8, 0x18, 0,    0,    0};
  bool sized = host->hooks.stage_call &&
               readAt<std::array<uint8_t, 11>>(base + 0x5ab9e6c) == setup &&
               host->hooks.stage_call(host->hooks.ctx, base + 0x5ab9e7f,
                                      base + 0x1895e90, sizeScanPool, nullptr,
                                      0, nullptr, false);
  logLine(sized ? "scan pool sizing staged"
                : "scan pool sizing unavailable, using default capacity");
  constexpr std::array<uint8_t, 9> prefix = {0xc5, 0xfa, 0x10, 0x42, 0x20,
                                             0x48, 0x83, 0xc2, 0x28};
  auto addr = host->title_base + 0x43a8b0;
  shelfHook = host->hooks.stage_entry &&
              readAt<std::array<uint8_t, 9>>(addr) == prefix &&
              host->hooks.stage_entry(host->hooks.ctx, addr, prefix.data(),
                                      prefix.size(), copyGroup, nullptr,
                                      host->title_base, nullptr);
  logLine(shelfHook ? "shelf scanner staged" : "shelf scanner unavailable");
}
void probeMetadata(bool ready) {
  if (!survey.started && ready)
    loadLabels();
  drainHits();
  auto base = host->title_base;
  if (!survey.started && ready)
    start(base);
  if (!survey.pool || survey.done)
    return;
  // The title traps at RVA 0x20a995e when this pool runs out. Keep
  // releasing pending references even when intake is paused.
  U limit = survey.pending.size();
  if (survey.mapPhase) {
    auto pool = readAt<Word>(base + 0x999b400);
    U capacity = pool ? readAt<U>(pool + 12) : 0;
    U used = pool ? readAt<U>(pool + 16) : 0;
    if (survey.retrying || survey.next >= survey.shelfStart)
      limit = survey.retrying ? 4 : 8;
    if (survey.next >= 16500)
      limit = 1;
    if (capacity && used <= capacity) {
      auto free = capacity - used;
      // Late shelf requests retained 64 entries each in the live trace.
      // Leave two such batches available for gameplay.
      constexpr U reserve = 2 * 64;
      if (free < reserve + 64) {
        limit = 0;
        if (survey.stalls++ % 300 == 0)
          report("metadata paused pool=%u/%u", used, capacity);
      } else if (free <= capacity / 2)
        limit = 1;
    }
    if (survey.lastLogged != survey.next &&
        (survey.lastLogged == empty ||
         (survey.next >= 16500 && survey.next % 20 == 0 &&
          survey.next != survey.end && limit))) {
      report("metadata next=%u slot=%u pool=%u/%u groups=%u placements=%u "
             "pickup_matches=%u",
             survey.next,
             survey.next < survey.end ? survey.maps[survey.next] : 0, used,
             capacity, groupsSeen.load(), placementsSeen.load(),
             pickupMatches.load());
      survey.lastLogged = survey.next;
    }
  }
  U pending = std::ranges::count_if(
      survey.pending, [](const Pending &p) { return p.ref != empty; });
  for (auto &p : survey.pending) {
    if (p.ref != empty) {
      bool loaded =
          ready && reinterpret_cast<Loaded>(base + 0x4e51f40)(p.index);
      auto slot = readAt<Slot>(p.slot);
      bool shelf = survey.mapPhase && readAt<U>(p.slot + 40) == 1;
      const auto shelfState =
          shelf ? readAt<uint8_t>(slot.resource ? slot.resource + 48 : 0) : 0;
      // Shelf coordinates come from the copy hook. Some populated slots
      // retain state 2 for the entire timeout even after streaming completes.
      // The low 16 bits of the streaming slot are stored at +20.
      bool populated = shelf && loaded && shelfState == 2 && p.ticks >= 4 &&
                       readAt<Word>(slot.resource + 8) &&
                       readAt<uint16_t>(slot.resource + 20) == uint16_t(p.name);
      bool inspected = loaded && (survey.mapPhase || slot.name == p.name) &&
                       slot.resource &&
                       (shelf ? shelfState == 1 || populated
                              : inspect(slot.resource, p.name));
      if (!inspected && ready && ++p.ticks < 120)
        continue;
      reinterpret_cast<Release>(base + 0x4fefc30)(&p.ref);
      if (p.ref != empty) {
        logLine("metadata release failed");
        survey.next = survey.end;
        continue;
      }
      --pending;
      if (populated)
        ++survey.stateTwo;
      if (!inspected) {
        if (survey.mapPhase && !survey.retrying)
          survey.retrySlots.push_back(p.name);
        ++survey.failed;
        if (ready && (survey.failed <= 20 || survey.failed % 100 == 0))
          report("metadata timeout slot=%u index=%u loaded=%d resource=%d "
                 "shelf=%d state=%02x ticks=%u",
                 p.name, p.index, loaded, slot.resource != 0, shelf,
                 unsigned(shelfState), p.ticks);
      }

      ++survey.completed;
      if (survey.completed % 50 == 0)
        report("metadata progress=%u pickups=%zu attachments_this_session=%zu "
               "duplicates=%u failed=%u",
               survey.completed, survey.positions.size(),
               survey.attached.size(), survey.duplicates, survey.failed);
    }
    if (!ready || pending >= limit || survey.next == survey.end)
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
    if (p.ref != empty)
      ++pending;
    else {
      if (survey.mapPhase && !survey.retrying)
        survey.retrySlots.push_back(p.name);
      ++survey.failed;
      if (survey.failed <= 20 || survey.failed % 100 == 0)
        report("metadata request rejected slot=%u index=%u", p.name, p.index);
    }
  }
  if (limit)
    survey.stalls = 0;
  if (survey.stalls == 300 && !pending && !survey.retrying &&
      survey.next < survey.end)
    saveProgress();
  if (survey.next == survey.end &&
      std::ranges::all_of(survey.pending,
                          [](auto &p) { return p.ref == empty; })) {

    drainHits();
    if (survey.mapPhase && !survey.retrying && !survey.retrySlots.empty()) {
      survey.retrying = true;
      survey.maps.swap(survey.retrySlots);
      survey.failed = 0;
      survey.next = 0;
      survey.end = survey.maps.size();
      report("metadata retry slots=%u concurrency=4", survey.end);
      return;
    }
    report(
        "shelf groups=%u placements=%u pickup_matches=%u populated_state_2=%u",
        groupsSeen.load(), placementsSeen.load(), pickupMatches.load(),
        survey.stateTwo);
    std::unordered_map<U, U> counts;
    for (auto &[id, pos] : survey.attached)
      if (auto it = audit.collectibleCategories.find(id);
          it != audit.collectibleCategories.end())
        ++counts[it->second];
    for (auto [category, n] : counts)
      report("attachment category=%08x unique_this_session=%u name=%s",
             category, n, categoryName(category));
    report("metadata complete unique=%zu duplicates=%u failed=%u "
           "attachments_this_session=%zu",
           survey.positions.size(), survey.duplicates, survey.failed,
           survey.attached.size());
    if (survey.mapPhase)
      report("interior complete blocks=%u unresolved=%u", survey.pages,
             survey.unresolved);
    if (survey.mapPhase && host->data_dir.len && ready) {
      std::error_code ec;
      std::filesystem::remove(checkpoint(), ec);
    }
    survey.done = survey.mapPhase || !ready || !startMaps(base);
  }
}

} // namespace guide
