#include "interior.hpp"
namespace guide {
void Interior::add(Block b) {
  switch (b.type) {
  case 0x9cc28be:
    rooms = b;
    break;
  case 0xd1cda668:
    groups = b;
    break;
  case 0xba049770:
    objects = b;
    break;
  case 0xea6b3a96:
    matrices = b;
    break;
  case 0xd3593fa6:
    if (b.contains(b.data, 218))
      entities = readAt<uint16_t>(b.data + 216);
    break;
  }
}
namespace {
struct List {
  Word data;
  uint16_t count, capacity;
  template <typename T> T get(U i) const {
    if (!data || i >= count || count > capacity)
      return {};
    return readAt<T>(data + i * sizeof(T));
  }
};
} // namespace
// Interior pickup positions are offsets from a particular object instance.
// The room maps each pickup group to an instance key, then to an entity
// index and a transform index. Ordinary entities precede instanced objects.
std::optional<Position> Interior::world(Word placement, Position local) const {
  if (!rooms.data || rooms.bytes % 592 || rooms.bytes > 592 * 256 ||
      objects.bytes % 368)
    return {};
  for (U off = 0; off < rooms.bytes; off += 592) {
    Word room = rooms.data + off;
    auto list = [&](U field) { return readAt<List>(room + field); };
    auto links = list(0x238);
    if (links.count > 1024)
      continue;
    for (U i = 0; i < links.count; ++i) {
      Word group = links.get<Word>(i);
      if (!groups.contains(group, 64))
        continue;
      Word first = readAt<Word>(group + 48);
      U count = readAt<U>(group + 40);
      if (!first || placement < first || (placement - first) % 80 ||
          (placement - first) / 80 >= count)
        continue;
      Word key = list(0x1f8).get<Word>(i);
      // Burg habitats share fixtures defined by the room archetype.
      // These two unrotated parents are absent from the instance list.
      if (readAt<Word>(room + 32) == 0x1e011b1f4f8ef302 &&
          (key == 0xb5a1bbbb64855c50 || key == 0x4d2c0f189e74905c)) {
        const Position fixture =
            key == 0xb5a1bbbb64855c50
                ? Position{-0.091033f, 0.090383f, 1.162885f, 0}
                : Position{-0.445313f, 0.971924f, 0.502808f, 0};
        return shelfWorld(
            readAt<Position>(room + 56), readAt<Position>(room + 16),
            {fixture.x + local.x, fixture.y + local.y, fixture.z + local.z, 0});
      }
      auto ids = list(0xe8);
      if (!key || ids.count > 8192)
        continue;
      for (U j = 0; j < ids.count; ++j) {
        if (ids.get<Word>(j) != key)
          continue;
        auto indices = list(0x108), instances = list(0x118);
        if (indices.count != ids.count || instances.count != ids.count)
          continue;
        U index = indices.get<U>(j), instance = instances.get<U>(j);
        if (index < entities || index - entities >= objects.bytes / 368)
          continue;
        Word obj = objects.data + 368 * (index - entities);
        auto transforms = readAt<List>(obj + 144);
        if (instance >= transforms.count)
          continue;
        Word addr = transforms.data + 64 * instance;
        if (!matrices.contains(addr, 48))
          continue;
        auto m = readAt<std::array<float, 12>>(addr);
        auto dot = [&](U k) {
          return m[k] * local.x + m[k + 1] * local.y + m[k + 2] * local.z +
                 m[k + 3];
        };
        return Position{dot(0), dot(4), dot(8), 0};
      }
    }
  }
  return {};
}
} // namespace guide

namespace guide {
// Entity rotations are stored as inverse unit quaternions.
std::optional<Position> shelfWorld(Position o, Position q, Position p) {
  float norm = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
  if (!(fabs(norm - 1) < 0.001f))
    return {};
  auto cross = [&](Position v) {
    return Position{q.y * v.z - q.z * v.y, q.z * v.x - q.x * v.z,
                    q.x * v.y - q.y * v.x, 0};
  };
  auto t = cross(p), u = cross(t);
  Position out{o.x + p.x + 2 * (u.x - q.w * t.x),
               o.y + p.y + 2 * (u.y - q.w * t.y),
               o.z + p.z + 2 * (u.z - q.w * t.z), 0};
  if (!(fabs(out.x) < 50000 && fabs(out.y) < 50000 && fabs(out.z) < 5000 &&
        fabs(out.x) + fabs(out.y) > 1))
    return {};
  return out;
}
} // namespace guide
