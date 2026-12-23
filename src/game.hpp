#pragma once
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <pengvin_mod.h>
#include <string>
#include <unordered_map>
#include <vector>

namespace guide {
using U = uint32_t;
using Word = uint64_t;
extern const pengvin_host_api_t *host;
#ifdef GUIDE_CARD_TOUR
void tourTick();
#endif
#ifdef GUIDE_SCAN_CARDS
void stageShelfScan();
void probeMetadata(bool ready);
#else
inline void probeMetadata(bool) {}
#endif
template <class T> T readAt(Word addr) {
  T out{};
  if (!addr ||
      !host->memory.read(addr, reinterpret_cast<uint8_t *>(&out), sizeof out))
    return {};
  return out;
}
void logLine(const char *);
void stage(const char *);
template <class... Args> void report(const char *fmt, Args... args) {
  char line[384];
  snprintf(line, sizeof line, fmt, args...);
  logLine(line);
}
constexpr U hash(const char *s) {
  U h = 0;
  while (*s) {
    h += *s++;
    h += h << 10;
    h ^= h >> 6;
  }
  h += h << 3;
  h ^= h >> 11;
  return h + (h << 15);
}
constexpr Word FOUND = 0xB2C37E9607C2C225, MODEL = 0xB1C45259EB284998,
               VECTOR = 0x34C0078901D1C621, ADD = 0x09692FFDAAB262AC,
               EXISTS = 0xBF7F4C4E327D05E8, REMOVE = 0xB8555AB50D3C3625;
template <class T>
bool call(Word native, std::initializer_list<Word> args, T &out) {
  Word result[4] = {};
  if (!host->natives.invoke(native, args.begin(), args.size(), result, 4)) {
    static std::unordered_map<Word, bool> failed;
    if (!failed[native]) {
      report("native %016lx invocation failed", native);
      failed[native] = true;
    }
    return false;
  }
  out = result[0];
  return true;
}
struct alignas(16) Position {
  float x, y, z, w;
};
} // namespace guide
