#pragma once
#include "collectibles.hpp"

namespace guide {
// GET_LOCATION_BLIP_COORDS -> 2f6a0d0 -> 2f04fe0 on 1.0.2.1.
// The lookup returns slot + 8. The runtime anchor count is at +0x4c there.
struct LocationSlot {
  U id, pad;
  Word definition;
  U fields[17];
  U anchors;
  Word runtime;
  U tail[28];
};
static_assert(offsetof(LocationSlot, anchors) == 0x54);
struct LocationGroup {
  uint8_t control[16];
  LocationSlot slots[16];
};
static_assert(sizeof(LocationGroup) == 0xd10);
constexpr Word BLIP_COORDS = 0x47BC079321F54746, CATEGORY = 0x382E44B1F99F91B5,
               NAME = 0x3D6802361C5BBB26, DISCOVERED = 0xABB2FEE2751F2952;
// Verified against the style at +0x88 of live game-owned blips in
// the pool at RVA 7bc6828. The type hash is definition + 8.
struct Spot {
  U type, style;
};
inline constexpr Spot spots[] = {
    {hash("vehiclejump"), hash("blip_style_stunt_jump")},
    {hash("knifeflight"), 0x3dc87852},
    {hash("basejump"), hash("blip_style_base_jump")}};
// Leaf types from the location registry. AHOL has eleven object types,
// all in the same artwork group. Do not select unrelated sibling rules.
constexpr U aholTypes[] = {0xc4efaeb9, 0xfcff4bb5, 0x0f71686f, 0x5afafa75,
                           0x6572f451, 0x498b4203, 0xe427aba8, 0x1f7a7321,
                           0x75210775, 0x764ccaa4, 0x379a5576};
constexpr U explorationTypes[] = {0xb4795e55, 0x5fdf2b9e,  0x6bc98fe6,
                                  0xa197ef2b, 0x89a2bc0b,  0x25370910,
                                  0xa6d43a68, aholTypes[0]};
constexpr const char *explorationNames[] = {"Curiosities",
                                            "Landmarks",
                                            "Sculptures",
                                            "1010 Murals",
                                            "Underwater Discoveries",
                                            "Under the Bridges",
                                            "No Flusher Tags",
                                            "AHOL",
                                            "Peewees Billboards"};
constexpr size_t billboards = std::size(explorationTypes);
// The title has two sets of county billboard labels, but no dedicated
// billboard type was identified. Only admit exact matches from the registry.
constexpr U billboardLabels[] = {0xa7e9d8ca, 0xb5e0f4b8, 0xb321ef3e,
                                 0x41c68c89, 0x96582961, 0x6591a968,
                                 0xb4135185, 0xb0fd539c};

extern std::atomic<U> billboardIds[std::size(billboardLabels)];
extern std::atomic<bool> haveBillboards;
bool anchorPosition(U id, U index, Position &p);
bool lookupRow(Word base, U id, LocationSlot &out);
bool gamePin(const Item &item);
U spotName(Word definition);
size_t explorationIndex(U type);
bool trackLocation(Word definition);

} // namespace guide
