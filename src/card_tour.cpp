#include "card_keys.hpp"
#include "cards.hpp"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <optional>

namespace guide {
namespace {
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
using Pair = std::array<Word, 2>;
constexpr Word player = 0x6471F11FF69D8A77, coords = 0x6C660BB25792A0F9,
               vehicle = 0xE5D157829F6B52FE, freeze = 0x294E68AB82610485,
               place = 0x53E25C7ADC65CCAE, collision = 0x9D5FCC36F5C8DF0E,
               loaded = 0xAD4630A3414E9FF6;
struct Target {
  U id;
  Position hint;
  Word model;
};
struct Pool {
  Word entries;
  U stride, capacity, used;
  U pad[5];
  Word flags;
};
static_assert(offsetof(Pool, flags) == 40);
Pool objects() {
  auto p = readAt<Pool>(readAt<Word>(host->title_base + 0xabbe2e8));
  if (!p.entries || !p.flags || p.stride != 272 || p.capacity != 27500 ||
      !p.used || p.used > p.capacity)
    return {};
  return p;
}
bool near(Position a, Position b, float radius) {
  return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z) < radius;
}
std::optional<Position> locate(const Target &t) {
  auto pool = objects();
  if (!pool.entries)
    return {};
  static std::array<U, 27500> flags;
  if (!host->memory.read(pool.flags, reinterpret_cast<uint8_t *>(flags.data()),
                         sizeof flags))
    return {};
  for (U i = 0; i < pool.capacity; i++) {
    if ((flags[i] & 65535) != 65535)
      continue;
    auto a = pool.entries + i * 272;
    if (readAt<Word>(a) != host->title_base + 0x633e180)
      continue;
    auto arch = readAt<Word>(a + 32);
    if (!arch || readAt<Word>(arch + 96) != t.model)
      continue;
    auto world = readAt<Word>(a + 240);
    if (!world)
      continue;
    auto pos = readAt<Position>(world);
    // Independently verify world XYZ against the local transform and 32 m
    // cells.
    auto cell = readAt<std::array<int16_t, 2>>(a + 124);
    auto local = readAt<Position>(a + 112);
    local.x += 32 * cell[0];
    local.y += 32 * cell[1];
    if (near(pos, t.hint, 40) && near(pos, local, 0.02f) &&
        readAt<Word>(a + 32) == arch &&
        readAt<U>(pool.flags + i * 4) == flags[i])
      return pos;
  }
  return {};
}
bool invoke(Word hash, std::initializer_list<Word> args, Pair *out = nullptr) {
  return host->natives.invoke(hash, args.begin(), args.size(),
                              out ? out->data() : nullptr, out ? 2 : 0);
}
struct Tour {
  enum Phase { Waiting, Visiting, Returning, Done } phase = Waiting;
  std::vector<Target> route;
  std::filesystem::path running;
  Pair ped{};
  Position home{};
  Clock::time_point next{}, since{};
  size_t index = 0, found = 0;
  bool held = false, recorded = false, frozen = false;
  std::optional<Position> last;
  bool load() {
    if (!host->data_dir.len)
      return false;
    std::filesystem::path path =
        std::string((const char *)host->data_dir.data, host->data_dir.len);
    path /= "card-tour.tsv";
    std::ifstream in(path);
    if (!in)
      return false;
    Target t{};
    while (in >> std::ws && !in.eof()) {
      if (!(in >> std::hex >> t.id >> t.hint.x >> t.hint.y >> t.hint.z) ||
          !std::ranges::contains(cardKeys, t.id, &CardKey::id) ||
          std::ranges::contains(route, t.id, &Target::id) ||
          !near(t.hint, {}, 20000) || !(std::abs(t.hint.z) < 1500) ||
          !call(MODEL, {t.id}, t.model) || !t.model)
        return false;
      route.push_back(t);
    }
    if (route.empty())
      return false;
    for (auto h : {player, coords, vehicle, freeze, place, collision, loaded})
      if (!host->natives.exists(h))
        return false;
    running = path;
    running.replace_extension("running");
    std::error_code ec;
    std::filesystem::rename(path, running, ec);
    return !ec;
  }
  bool move(Position p) {
    auto [xy, z] = std::bit_cast<Pair>(p);
    invoke(collision, {xy, U(z)});
    return invoke(place, {ped[0], ped[1], xy, U(z), 0, 0, 0, 0});
  }
  void finish() {
    if (!invoke(freeze, {ped[0], ped[1], 0})) {
      logLine("tour unfreeze failed, retrying");
      return;
    }
    phase = Done;
    report("tour finished live=%zu targets=%zu", found, route.size());
    std::error_code ec;
    if (found == route.size()) {
      std::filesystem::remove(running, ec);
    } else {
      auto retry = running;
      retry.replace_extension("tsv");
      if (!std::filesystem::exists(retry, ec) && !ec)
        std::filesystem::rename(running, retry, ec);
      if (!ec)
        logLine("tour available again on next launch");
    }
    if (ec)
      logLine("tour route cleanup failed");
  }
  void travel(Clock::time_point now) {
    last.reset();
    recorded = false;
    if (!frozen && !invoke(freeze, {ped[0], ped[1], 1})) {
      logLine("tour freeze failed");
      phase = Done;
      return;
    }
    frozen = true;
    since = now;
    if (index < route.size()) {
      auto p = route[index].hint;
      // Stay clear of the actual pickup. Hints never become marker coordinates.
      p.z += 2;
      if (move(p)) {
        report("tour stop=%zu/%zu item=%08x", index + 1, route.size(),
               route[index].id);
        return;
      }
      logLine("tour move failed, returning");
    }
    phase = Returning;
    if (!move(home)) {
      logLine("tour return failed");
      finish();
    }
  }
  void tick() {
    auto now = Clock::now();
    if (phase == Done || !host->input.is_key_down)
      return;
    const bool down = host->input.is_key_down(0x27);
    const bool advance =
        down && !held &&
        (!host->input.window_focused || host->input.window_focused());
    held = down;
    if (!advance && (now < next || phase == Waiting))
      return;
    next = now + 500ms;
    Pair current{}, result{};
    if (!invoke(player, {}, &current) || current == Pair{})
      return;
    if (phase == Waiting) {
      if (!invoke(vehicle, {current[0], current[1], 0}, &result) ||
          result != Pair{} || !objects().entries) {
        logLine("tour needs player on foot and object pool ready");
        since = {};
        return;
      }

      if (!invoke(coords, {current[0], current[1], 1}, &result))
        return;
      home = std::bit_cast<Position>(result);
      if (!near(home, {}, 20000) || near(home, {}, 1))
        return;
      home.w = 0;
      if (!load()) {
        phase = Done;
        logLine("tour inactive or route invalid");
        return;
      }
      ped = current;
      phase = Visiting;
      travel(now);
      return;
    }
    if (current != ped) {
      logLine("tour player changed, stopping");
      finish();
      return;
    }
    if (phase == Returning) {
      U ready = 0;
      if (now - since >= 2s &&
          ((call(loaded, {ped[0], ped[1]}, ready) && (ready & 255)) ||
           now - since >= 12s))
        finish();
      return;
    }
    std::error_code ec;
    if (!std::filesystem::exists(running, ec)) {
      index = route.size();
      travel(now);
      return;
    }
    auto &t = route[index];
    if (frozen) {
      U ready = 0;
      if (now - since < 1s)
        return;
      if (!call(loaded, {ped[0], ped[1]}, ready) || !(ready & 255)) {
        if (now - since > 12s) {
          logLine("tour collision timeout, returning");
          index = route.size();
          travel(now);
        }
        return;
      }
      if (!invoke(freeze, {ped[0], ped[1], 0}))
        return;
      frozen = false;
      logLine("tour ready, press Right Arrow to continue");
    }
    if (!recorded) {
      auto live = locate(t);
      if (live && last && near(*live, *last, 0.01f)) {
        report("tour live item=%08x model=%016lx xyz=%.6f %.6f %.6f", t.id,
               t.model, live->x, live->y, live->z);
        ++found;
        recorded = true;
      }
      last = live;
    }
    if (!advance)
      return;
    result = {};
    if (!invoke(vehicle, {ped[0], ped[1], 0}, &result) || result != Pair{})
      return;
    if (!recorded) {
      U collected = 0;
      bool ok = call(FOUND, {t.id}, collected);
      report("tour miss item=%08x collected=%d", t.id,
             ok ? int(bool(collected)) : -1);
    }
    ++index;
    travel(now);
  }
};
} // namespace
void tourTick() {
  static Tour tour;
  tour.tick();
}
} // namespace guide
