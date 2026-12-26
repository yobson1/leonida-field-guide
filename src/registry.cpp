#include "registry.hpp"
#include "collections.hpp"
#include <algorithm>
#include <span>

namespace guide {
Audit audit;
std::vector<Item> items;
Table current{};
U bucket{};
bool locate(U id, Word data, Position &pos) {
  auto fields = readAt<Word>(data + 0x60);
  auto count = readAt<uint16_t>(data + 0x68);
  if (!fields || count > 256)
    return false;
  // GET_DATA_VECTOR dispatches to a virtual accessor even for non-vector
  // fields. Only query position keys actually present on this record.
  for (U i = 0; i < count; i++) {
    auto field = readAt<Word>(fields + 8 * i);
    U key = readAt<U>(field + 8);
    for (auto name :
         {"position", "location", "coords", "pos", "coordinates",
          "spawn_position", "spawn_location", "spawn_coords", "world_position",
          "vposition", "vcoords", "vpos", "pickup_position", "pickup_location",
          "start_position", "start_pos", "blip_position"}) {
      if (hash(name) != key)
        continue;
      U ok;
      pos = {};
      if (call(VECTOR, {id, key, (Word)&pos}, ok) && ok &&
          fabs(pos.x) < 50000 && fabs(pos.y) < 50000 && fabs(pos.z) < 5000 &&
          fabs(pos.x) + fabs(pos.y) > 1)
        return true;
    }
  }
  return false;
}
void scan(Table table) {
  // game_scarlett_master 1.0.2.1: lookup RVA 154f340, chain lookup 504440.
  for (int budget = 32; budget-- && bucket < table.count;) {
    Word p = readAt<Word>(table.buckets + 8 * bucket);
    const auto bucketStart = items.size();
    for (int depth = 0; p && depth < 128; depth++) {
      auto node = readAt<Node>(p);
      p = node.next;
      if (!node.object || node.id % table.count != bucket)
        break;
      Word data = readAt<Word>(node.object + 8);
      Word model = 0;
      if (!data || !call(MODEL, {node.id}, model))
        continue;
      U category = readAt<U>(data + 0x30);
      auto kind = classify(category, model);
      // Both meteorite groups contain #168. Equal IDs share a hash bucket.
      if (kind == Meteor &&
          std::ranges::any_of(
              std::span(items).subspan(bucketStart), [&](const Item &item) {
                return item.kind == Meteor && item.id == node.id;
              }))
        continue;
      static std::unordered_map<U, bool> reported;
      if (reported.size() < 256 && !reported.contains(category)) {
        reported[category] = true;
        char line[320];
        int n = snprintf(line, sizeof line,
                         "Leonida Field Guide category=%08x sample=%08x "
                         "model=%016lx fields=",
                         category, node.id, model);
        Word fields = readAt<Word>(data + 0x60);
        for (int j = 0; fields && j < 20 && j < readAt<uint16_t>(data + 0x68);
             j++)
          n += snprintf(line + n, sizeof line - n, "%08x ",
                        readAt<U>(readAt<Word>(fields + 8 * j) + 8));
        logLine(line);
      }
      audit.total++;
#ifdef GUIDE_SCAN_CARDS
      if (node.id != category)
        audit.collectibleCategories.emplace(node.id, category);
#endif

      Position pos{};
      bool photo = (category == tagCategory || category == boardCategory) &&
                   photoCategory(node.id) == category;
      audit.matched += kind != Unknown || photo;
      bool located =
          photo ? photoVector(data, pos) : kind && locate(node.id, data, pos);
      if (photo) {
        U index = category == tagCategory ? 0 : 1;
        audit.photos[index]++;
        audit.vectors[index] += located;
        Item pin{node.id, Unknown, pos};
        pin.photoTitle = index ? boardTitle : tagTitle;
        pin.waitingForAnchor = !located;
        items.push_back(pin);
      } else if (auto c = collectionFor(kind); c && c->groupTitle(category)) {
        U title = readAt<U>(data + 0x44);
        if (kind == Meteor || kind == Flamingo) {
          U number = fieldNumber(kind, node.id, pos);
          located = number != 0;
          if (located)
            title = fieldLabel(kind, number);
        }
        if (located || (c->position && c->position(node.id, pos))) {
          ++audit.pickups;
          items.push_back({node.id, kind, pos, 0, 0, title});
          items.back().setTitle = c->groupTitle(category);
        }
      } else if (located)
        items.push_back({node.id, kind, pos});
      else if (kind)
        audit.unresolved[node.id] = kind;
      U found = ~0u;
      if (kind || photo)
        call(FOUND, {node.id}, found);
      if (audit.file) {
        audit.file << "item\t" << std::hex << node.id << '\t' << category
                   << '\t' << model << std::dec << '\t' << kind << '\t'
                   << int(found) << '\t' << located << '\n';
      }
    }
    bucket++;
    if (bucket == table.count) {
      if (audit.file)
        audit.file.flush();
      report("collectibles=%u matched=%u missing positions=%zu", audit.total,
             audit.matched,
             audit.matched - items.size() + audit.photos[0] + audit.photos[1] -
                 audit.vectors[0] - audit.vectors[1]);
      char line[128];
      snprintf(line, sizeof line,
               "Leonida Field Guide tracking %zu items across %u buckets",
               items.size(), bucket);
      logLine(line);
    }
  }
}
void Audit::logExploration() const {
  for (size_t i = 0; i < std::size(exploration); ++i) {
    U linked = 0;
    for (const auto &pin : exploration[i].pins)
      linked += gamePin(pin);
    report("Exploration %s discovered at scan=%u total=%zu native pins=%u",
           explorationNames[i], exploration[i].known,
           exploration[i].pins.size(), linked);
  }
}
void Audit::start() {
  *this = Audit{};
  haveBillboards.store(false);
  for (auto &id : billboardIds)
    id.store(0);
  if (host->data_dir.len) {
    std::string dir((const char *)host->data_dir.data, host->data_dir.len);
    file.open(dir + "/registry.tsv");
  }
  report("scan begins, buckets=%u registry.tsv=%s", current.count,
         file.is_open() ? "open" : "unavailable");
}
void Audit::inspectLocations() {
  if (done)
    return;
  U groups = readAt<U>(host->title_base + 0x9e25070);
  Word ptr = readAt<Word>(host->title_base + 0x9e25078);
  if (!groups || groups > 65536 || !ptr) {
    stage("waiting for location registry");
    return;
  }
  if (!group)
    report("location registry groups=%u", groups);
  for (int budget = 4; budget-- && group < groups; group++) {
    auto block = readAt<LocationGroup>(ptr + sizeof(LocationGroup) * group);
    for (int i = 0; i < 16; i++) {
      auto slot = block.slots[i];
      if (!slot.id || block.control[i] != (slot.id & 127))
        continue;
      alignas(16) U category[8] = {}, name[8] = {};
      U ok = 0, discovered = 0;
      call(CATEGORY, {slot.id, (Word)category}, ok);
      call(NAME, {slot.id, (Word)name}, ok);
      call(DISCOVERED, {slot.id}, discovered);
      U type = slot.definition ? readAt<U>(slot.definition + 8) : 0;
      size_t kind = explorationIndex(type);
      U photo = photoCategory(slot.id);
      if (photo)
        kind = photo == boardCategory ? billboards : 6;
      bool match = photo || kind != billboards;
      if (!match && slot.definition && slot.anchors == 1 && slot.runtime) {
        U label = spotName(slot.definition);
        for (size_t j = 0; j < std::size(billboardLabels); ++j) {
          U key = billboardLabels[j];
          if (label != key && name[0] != key && slot.id != key)
            continue;
          billboardIds[j].store(slot.id);
          haveBillboards.store(true);
          match = true;
          break;
        }
      }
      Word address = ptr + sizeof(LocationGroup) * group +
                     offsetof(LocationGroup, slots) + i * sizeof(LocationSlot);
      if (match) {
        exploration[kind].known += discovered != 0;
        exploration[kind].pins.push_back(
            {slot.id, Unknown, {}, 0, 0, 0, ptr, address});
      }
      locations++;
      categoryCounts[category[0]]++;
      if (file)
        file << "location\t" << std::hex << slot.id << '\t' << category[0]
             << '\t' << name[0] << '\t' << discovered << std::dec << '\t'
             << slot.anchors << '\t' << std::hex << type << std::dec << '\n';
      references(slot.id, 0, "slot", std::bit_cast<std::array<U, 52>>(slot));
      if (slot.definition)
        references(slot.id, 0, "definition",
                   readAt<std::array<U, 14>>(slot.definition));
      if (!slot.runtime || slot.anchors > 1024)
        continue;
      for (U index = 0; index < slot.anchors; index++) {
        references(slot.id, index, "runtime",
                   readAt<std::array<U, 16>>(slot.runtime + 64 * index));
        Position pos{};
        if (!anchorPosition(slot.id, index, pos)) {
          invalid++;
          continue;
        }
        valid++;
        if (slot.anchors == 1) {
          for (size_t j = 0; j < std::size(spots); j++) {
            if (type != spots[j].type)
              continue;
            totals[j]++;
            known[j] += discovered != 0;
            items.push_back({slot.id, Jump, pos, 0, spots[j].style,
                             spotName(slot.definition), ptr, address});
          }
        }
        U id = unresolved.contains(slot.id) ? slot.id : name[0];
        if (unresolved.contains(id)) {
          auto &match = byName[id];
          match.pos = pos;
          match.count++;
        }
        if (file)
          file << "anchor\t" << std::hex << slot.id << std::dec << '\t' << index
               << '\t' << pos.x << '\t' << pos.y << '\t' << pos.z << '\n';
      }
    }
  }
  if (group >= groups) {
    done = true;
    report("photo vectors/records No Flusher Tags=%u/%u Peewees "
           "Billboards=%u/%u",
           vectors[0], photos[0], vectors[1], photos[1]);
    report("stunt spots (discovered/total) jumps=%u/%u knife=%u/%u base=%u/%u",
           known[0], totals[0], known[1], totals[1], known[2], totals[2]);
    U joined = 0;
    for (auto &[id, match] : byName) {
      const auto &p = match.pos;
      if (match.count != 1 || !(fabs(p.x) < 50000 && fabs(p.y) < 50000 &&
                                fabs(p.z) < 5000 && fabs(p.x) + fabs(p.y) > 1))
        continue;
      items.push_back({id, unresolved.at(id), p});
      joined++;
    }
    report("unique ID or name matches=%u total located=%zu", joined,
           items.size());
    if (file)
      file.flush();
    report("locations=%u categories=%zu valid anchors=%u rejected=%u",
           locations, categoryCounts.size(), valid, invalid);
  }
}

} // namespace guide
