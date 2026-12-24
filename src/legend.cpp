#include "legend.hpp"
#include <limits>

namespace guide {
// 1.0.2.1: the map refresh routine at 0x80eda0 calls the flag resolver
// with R14 = location, RBX = &localFlags. Both registers are nonvolatile.
// Only change the caller's stack copy, never the location or save record.
std::atomic<U> revealed{0};
void displayLocations(uintptr_t base, pengvin_regs_t *regs) {
  if (!regs->r14 || regs->rbx < regs->rsp || regs->rbx - regs->rsp != 0xac ||
      regs->rbx % 4)
    return;
  U flags;
  memcpy(&flags, (const void *)regs->rbx, 4);
  Word definition;
  memcpy(&definition, (const void *)regs->r14, 8);
  if (!definition)
    return;
  auto category = categorySetting(definition);
  if (!category)
    return;
  if (!category->enabled) {
    if (flags == 1) {
      flags = 0;
      memcpy((void *)regs->rbx, &flags, 4);
    }
    return;
  }
  if (base)
    tintLocation(base, regs->r14, definition);
  if (!flags) {
    flags = 1;
    memcpy((void *)regs->rbx, &flags, 4);
    revealed.fetch_add(1, std::memory_order_relaxed);
  }
}
bool staged = false;
// The map rule evaluator at 0x51d29c0 independently queries the original
// discovery bit. Its leaf selector at 0x2f06c60 returns rule[4] when hidden
// and rule[5] when visible. Redirect just this invocation's input so the
// unflagged branch reads the visible choice. Neither rule nor progress is
// modified. Check the complete leaf body before installing this hook.
std::atomic<U> selected{0};
void selectLocationRule(uintptr_t base, pengvin_regs_t *regs) {
  if (regs->ret != base + 0x51d2a16 || regs->r8 != base + 0x9e254c0 ||
      !regs->rcx)
    return;
  Word location, definition;
  memcpy(&location, (const void *)(regs->r8 + 0x128), 8);
  if (!location)
    return;
  U flags;
  memcpy(&flags, (const void *)(location + 0x10), 4);
  if (flags)
    return;
  memcpy(&definition, (const void *)location, 8);
  if (!definition)
    return;
  if (trackLocation(definition)) {
    regs->rcx += 4;
    selected.fetch_add(1, std::memory_order_relaxed);
  }
}
bool scannedRow(Word base, U id) {
  LocationSlot slot{};
  if (!lookupRow(base, id, slot) || !slot.definition || !(slot.fields[2] & 1))
    return false;
  U type = readAt<U>(slot.definition + 8);
  return photoCategory(id) ||
         (type != 0x25370910 && explorationIndex(type) != billboards);
}
std::atomic<U> demoted{}, tinted{}, sortedRows{};
// 2b16888 computes a distance key. The next call looks up its temporary
// destination, then stores EBP. Leave positions and actual distances alone.
void sortLegend(uintptr_t base, pengvin_regs_t *regs) {
  if (!regs->rbx || regs->rbx != regs->rdx || regs->rbp >= 100000)
    return;
  sortedRows.fetch_add(1, std::memory_order_relaxed);
  if (scannedRow(base, readAt<U>(regs->rbx))) {
    regs->rbp += 100000;
    demoted.fetch_add(1, std::memory_order_relaxed);
  }
}

static Word pinAddress(Word manager, U handle) {
  if (!handle || !manager)
    return 0;
  auto pool = readAt<std::array<U, 4>>(manager);
  Word data = std::bit_cast<Word>(std::array<U, 2>{pool[0], pool[1]});
  U index = handle >> 8;
  if (!data || pool[2] != 0x150 || index >= pool[3] || pool[3] > 65536)
    return 0;
  Word pin = data + index * 0x150;
  if (readAt<U>(pin + 0x140) != handle || readAt<Word>(pin + 0x50) != pin)
    return 0;
  return pin;
}

std::atomic<U> pinZoomOverrides{};
// Index by pool slot, but compare the whole generation-tagged handle and
// sprite. The renderer also visits game-owned pins with identical styles.
static std::array<std::atomic<Word>, 65536> fullPins{};
void forgetPin(U handle) {
  if ((handle >> 8) >= fullPins.size())
    return;
  auto &slot = fullPins[handle >> 8];
  auto token = slot.load();
  if ((token >> 32) == handle)
    slot.compare_exchange_strong(token, 0);
}
// 1.0.2.1 pause-map icon renderer, immediately before multiplying the draw
// scale. RSI is the current pin. R12B selects full vs reduced icon opacity,
// XMM0 holds this draw's scale factor. Never change the shared zoom profile.
void fullPinIcon(uintptr_t, pengvin_regs_t *regs) {
  if (!regs->rsi || (regs->r12 & 0xff))
    return;
  auto field = [&](size_t offset) {
    U value;
    memcpy(&value, reinterpret_cast<const void *>(regs->rsi + offset),
           sizeof value);
    return value;
  };
  U handle = field(0x140);
  if (!handle || (handle >> 8) >= fullPins.size() ||
      fullPins[handle >> 8].load(std::memory_order_relaxed) !=
          ((Word(handle) << 32) | field(0x100)))
    return;
  regs->r12 |= 1;
  regs->xmm[0][0] =
      (regs->xmm[0][0] & 0xffffffff00000000ULL) | std::bit_cast<U>(1.f);
  pinZoomOverrides.fetch_add(1, std::memory_order_relaxed);
}

// On 1.0.2.1 the low bit at +0xa9 controls the radar independently of the
// pause map. The game maintains squared distance even for offscreen pins.
static bool updateRadar(Word pin, U handle, const PickupSettings *settings,
                        uint8_t *startupMask, bool created) {
  if (!settings)
    return false;
  // ADD can return before the game computes distance or applies the map
  // filter. Hide all channels until the next sync, then restore the native
  // mask and apply range limits in a single write.
  if (created && startupMask) {
    *startupMask = readAt<uint8_t>(pin + 0xa9);
    constexpr uint8_t hidden = 0;
    return *startupMask && readAt<U>(pin + 0x140) == handle &&
           host->memory.write(pin + 0xa9, &hidden, 1);
  }
  float distanceSquared = readAt<float>(pin + 0x108);
  const bool quick = settings->quick.visible(distanceSquared);
  bool radar = settings->radar.visible(distanceSquared);
  // A destination should still point towards the selected pickup at the edge.
  // 0xb9dc88a0 marks map focus. Only 0x3900f5cf follows the GPS target.
  constexpr U destinationModifier = 0x3900f5cf;
  if (!radar) {
    auto count = readAt<U>(pin + 0x44);
    auto list = readAt<Word>(pin + 0x48);
    if (list && count <= 32)
      for (U i = 1; i < count; ++i)
        if (readAt<U>(list + i * sizeof(U)) == destinationModifier) {
          radar = true;
          break;
        }
  }
  uint8_t mask;
  if (!host->memory.read(pin + 0xa9, &mask, 1) ||
      readAt<U>(pin + 0x140) != handle)
    return false;
  auto previous = mask;
  if (startupMask && *startupMask && !mask)
    mask = *startupMask;
  mask = (mask & ~1u) | unsigned(radar);
  // Quick navigation (Z/D-pad down) uses bit 2 for floating world icons.
  mask = (mask & ~4u) | (quick ? 4u : 0u);
  if (mask != previous && !host->memory.write(pin + 0xa9, &mask, 1))
    return false;
  if (startupMask)
    *startupMask = 0;
  return mask != previous;
}

void stylePin(Word manager, U handle, const PinStyle &style,
              uint8_t *startupMask, bool created) {
  Word pin = pinAddress(manager, handle);
  if (!pin || !host->memory.write || readAt<U>(pin + 0x100) != style.sprite ||
      readAt<U>(pin + 0x88) != style.style)
    return;
  fullPins[handle >> 8].store(
      style.fullSize ? (Word(handle) << 32) | style.sprite : 0,
      std::memory_order_relaxed);
  // Preserve the existing per-channel alpha.
  auto colors = readAt<std::array<U, 4>>(pin + 0xf0);
  auto desired = colors;
  if (style.palette != std::array<U, 4>{})
    for (size_t i = 0; i < desired.size(); ++i)
      desired[i] = (colors[i] & 0xff000000) | style.palette[i];
  // +0x88 determines artwork. Only the first style in the per-pin list
  // selects its category. Never replace waypoint or other modifiers.
  bool changedFilter = false;
  if (style.filter && readAt<U>(pin + 0x44)) {
    Word list = readAt<Word>(pin + 0x48);
    U current = readAt<U>(list);
    if (list && current != *style.filter &&
        (current == style.style || current == explorationFilter ||
         current == 0) &&
        readAt<U>(pin + 0x140) == handle && readAt<Word>(pin + 0x48) == list)
      changedFilter = host->memory.write(
          list, reinterpret_cast<const uint8_t *>(&*style.filter), sizeof(U));
  }
  bool changedRadar =
      updateRadar(pin, handle, style.settings, startupMask, created);
  constexpr float range = std::numeric_limits<float>::max();
  bool changeRange = style.fullSize && readAt<float>(pin + 0x10c) != range;
  if ((colors == desired && !changeRange && !changedFilter && !changedRadar) ||
      readAt<U>(pin + 0x140) != handle)
    return;
  if (colors != desired)
    host->memory.write(pin + 0xf0, (const uint8_t *)desired.data(),
                       sizeof desired);
  if (changeRange)
    host->memory.write(pin + 0x10c, (const uint8_t *)&range, sizeof range);
  auto version = readAt<uint8_t>(pin + 0x118);
  ++version;
  host->memory.write(pin + 0x118, &version, 1);
}

// Match the four native tint channels used by incomplete jumps. Preserve
// alpha, selection effects and unrelated styles. The color setter at
// c659b0 bumps the version byte at +118 when a channel changes.
void colorPin(Word manager, U handle, bool discovered) {
  Word pin = pinAddress(manager, handle);
  if (!pin)
    return;
  constexpr U white = 0xf9f9f9, purple = 0xf7a0c6;
  auto colors = readAt<std::array<U, 4>>(pin + 0xf0);
  bool changed = false;
  for (auto &c : colors) {
    if ((c & 0xffffff) != (discovered ? purple : white))
      continue;
    c = (c & 0xff000000) | (discovered ? white : purple);
    changed = true;
  }
  if (!changed || !host->memory.write || readAt<U>(pin + 0x140) != handle)
    return;
  auto version = readAt<uint8_t>(pin + 0x118);
  if (host->memory.write(pin + 0xf0, (const uint8_t *)colors.data(),
                         sizeof colors)) {
    ++version;
    host->memory.write(pin + 0x118, &version, 1);
    tinted.fetch_add(1, std::memory_order_relaxed);
  }
}
void tintLocation(Word base, Word location, Word definition) {
  U type = readAt<U>(definition + 8);
  if (type == 0x25370910 || (explorationIndex(type) == billboards &&
                             !photoCategory(readAt<U>(definition))))
    return;
  U count = readAt<U>(location + 0x4c);
  Word runtime = readAt<Word>(location + 0x50);
  if (!runtime || count > 2)
    return;
  U flags = readAt<U>(location + 0x10);
  if (flags > 1)
    return;
  Word manager = readAt<Word>(base + 0x7bc6828);
  for (U i = 0; i < count; ++i)
    colorPin(manager, readAt<U>(runtime + i * 64 + 44), flags == 1);
}

} // namespace guide
