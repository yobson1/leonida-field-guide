#pragma once
#include "locations.hpp"
#include "pins.hpp"

namespace guide {
constexpr uint8_t selectorCode[] = {
    0x48, 0x89, 0xd0, 0x49, 0x8b, 0x90, 0x28, 0x01, 0x00, 0x00, 0x48, 0x85,
    0xd2, 0x74, 0x0b, 0xf6, 0x42, 0x10, 0x01, 0x75, 0x09, 0x8b, 0x49, 0x10,
    0xeb, 0x07, 0x31, 0xc9, 0xeb, 0x03, 0x8b, 0x49, 0x14, 0x89, 0x08, 0xc3};

extern std::atomic<U> revealed, selected, demoted, tinted, sortedRows;
extern bool staged;
void displayLocations(uintptr_t base, pengvin_regs_t *regs);
void selectLocationRule(uintptr_t base, pengvin_regs_t *regs);
void sortLegend(uintptr_t base, pengvin_regs_t *regs);
extern std::atomic<U> pinZoomOverrides;
void fullPinIcon(uintptr_t, pengvin_regs_t *regs);

void colorPin(Word manager, U handle, bool discovered);
void tintLocation(Word base, Word location, Word definition);

} // namespace guide
