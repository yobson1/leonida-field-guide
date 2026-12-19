#include "cards.hpp"
#include "card_menu.hpp"
namespace guide {
namespace {
// 1.0.2.1 streamed placements. Spawn requests can outlive their pool slot,
// so validate the referenced placement again before retaining its position.
struct Pool {
  Word entries;
  U stride, capacity;
};
// The word at +0x48 is a flag. The following word matches Request::id.
constexpr Word placementIdOffset = 0x4c;
struct Request {
  Word placement;
  U id, key;
  Word reserved, model;
  std::byte tail[88];
};
static_assert(sizeof(Request) == 120);
} // namespace
void CardTracker::poll() {
  auto pool = readAt<Pool>(readAt<Word>(host->title_base + 0x875e8c8));
  if (!pool.entries || pool.stride != sizeof(Request) || !pool.capacity ||
      pool.capacity > 1024)
    return;
  ++searches;
  for (U i = 0; i < pool.capacity; i += 32) {
    std::array<Request, 32> batch{};
    auto count = std::min<U>(32, pool.capacity - i);
    Word addr = pool.entries + i * sizeof(Request);
    if (!host->memory.read(addr, reinterpret_cast<uint8_t *>(batch.data()),
                           count * sizeof(Request)))
      continue;
    for (U j = 0; j < count; ++j) {
      auto &r = batch[j];
      if (!r.placement || !r.model)
        continue;
      auto it = models.find(r.model);
      if (it == models.end())
        continue;
      auto [group, index] = it->second;
      auto &card = sets[group][index];
      if (card.located)
        continue;
      ++checked;
      if (readAt<U>(r.placement + placementIdOffset) != r.id)
        continue;
      auto pos = readAt<Position>(r.placement);
      if (!(fabs(pos.x) < 50000 && fabs(pos.y) < 50000 && fabs(pos.z) < 5000 &&
            fabs(pos.x) + fabs(pos.y) > 1))
        continue;
      auto latest = readAt<Request>(addr + j * sizeof(Request));
      if (latest.model != r.model || latest.placement != r.placement ||
          latest.id != r.id ||
          readAt<U>(r.placement + placementIdOffset) != r.id)
        continue;
      U found;
      if (!call(FOUND, {card.id}, found) || found)
        continue;
      card.located = true;
      ++located;
      items.push_back({card.id, Card, pos, 0, 0, card.label});
      items.back().setTitle = setTitles[group];
      report("card set=%08x item=%08x label=%08x position=%.2f %.2f %.2f",
             cardSets[group], card.id, card.label, pos.x, pos.y, pos.z);
    }
  }
}
} // namespace guide
