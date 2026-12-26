#include "card_keys.hpp"
#include "interior.hpp"
#include "legend.hpp"
#include "models.hpp"
#include "pickup_menu.hpp"
#include "registry.hpp"
#include <unordered_set>
using namespace guide;
#include <cassert>
static void testInterior() {
  auto shelf = shelfWorld({-4233.384766f, -102.516556f, 37.913841f, 0},
                          {0, 0, 0, 1}, {-0.040527f, 0.096855f, 0.722183f, 0});
  assert(shelf && fabs(shelf->x + 4233.425293f) < 0.001 &&
         fabs(shelf->y + 102.419701f) < 0.001 &&
         fabs(shelf->z - 38.636024f) < 0.001);
  assert(!shelfWorld({}, {}, {}));
  Word room[74]{}, object[46]{}, group[8]{}, placement[20]{};
  Word link = (Word)group, key = 123;
  U index = 3, instance = 1;
  float matrix[32]{};
  matrix[17] = -1;
  matrix[19] = 100;
  matrix[20] = 1;
  matrix[23] = 200;
  matrix[26] = 1;
  matrix[27] = 10;
  auto list = [&](size_t field, Word data) {
    room[field / 8] = data;
    room[field / 8 + 1] = 0x10001;
  };
  list(0x238, (Word)&link);
  list(0x1f8, (Word)&key);
  list(0xe8, (Word)&key);
  list(0x108, (Word)&index);
  list(0x118, (Word)&instance);
  group[5] = 2;
  group[6] = (Word)placement;
  object[18] = (Word)matrix;
  object[19] = 0x20002;
  Interior interior;
  interior.add({0x9cc28be, sizeof room, (Word)room});
  interior.add({0xd1cda668, sizeof group, (Word)group});
  interior.add({0xba049770, sizeof object, (Word)object});
  interior.add({0xea6b3a96, sizeof matrix, (Word)matrix});
  interior.entities = 3;
  auto resolve = [&] {
    return interior.world((Word)&placement[10], {0.25f, 0.5f, 1, 1});
  };
  auto pos = resolve();
  assert(pos && pos->x == 99.5f && pos->y == 200.25f && pos->z == 11 &&
         !pos->w);
  index = 2;
  assert(!resolve());
  index = 3;
  instance = 2;
  assert(!resolve());
  instance = 1;
  Word fixture = 0xb5a1bbbb64855c50;
  list(0x1f8, (Word)&fixture);
  assert(!resolve());
  room[4] = 0x1e011b1f4f8ef302;
  Position origin{-9680.501953f, 3352.990479f, -30.277784f, 0},
      rotation{0, 0, 0, 1};
  memcpy(room + 7, &origin, sizeof origin);
  memcpy(room + 2, &rotation, sizeof rotation);
  auto burg =
      interior.world((Word)placement, {-2.367188f, -1.098633f, -0.245375f, 0});
  assert(burg && fabs(burg->x + 9682.959961f) < 0.001 &&
         fabs(burg->y - 3351.982178f) < 0.001 &&
         fabs(burg->z + 29.360273f) < 0.001);
  list(0x1f8, (Word)&key);
  group[5] = 1;
  assert(!resolve());
}
static void testSettings() {
  static pengvin_config_int_fn update;
  static uintptr_t target;
  static U count;
  pengvin_config_api_t api{};
  static bool defaults[64];
  static int64_t ranges[64];
  api.register_bool = [](uintptr_t, pengvin_utf8_t, pengvin_utf8_t,
                         pengvin_utf8_t, bool initial, pengvin_config_bool_fn,
                         uintptr_t) {
    defaults[++count] = initial;
    return count;
  };
  api.get_bool = [](uintptr_t, U id) { return defaults[id]; };
  api.register_int = [](uintptr_t, pengvin_utf8_t key, pengvin_utf8_t,
                        pengvin_utf8_t, int64_t initial, int64_t, int64_t,
                        int64_t, pengvin_config_int_fn cb, uintptr_t user) {
    if (std::string_view((const char *)key.data, key.len) ==
        "cards_quick_metres") {
      update = cb;
      target = user;
      initial = 750;
    }
    ranges[++count] = initial;
    return count;
  };
  api.get_int = [](uintptr_t, U id) { return ranges[id]; };
  registerSettings(api);
  assert(count == std::size(spots) + std::size(explorationNames) + 9);
  assert(update && cardSettings.quick.metres == 750);
  assert(cardSettings.quick.visible(51 * 51));
  update(target, 0, 50);
  assert(!cardSettings.quick.visible(51 * 51));
  for (auto v : {&cardSettings.quick, &cardSettings.radar}) {
    float d = v->metres;
    assert(v->visible(d * d) && !v->visible(d * d + 1));
  }
}
int main() {
  testSettings();
  std::unordered_set<U> ids;
  U lastPickup = 0;
  for (auto key : cardKeys) {
    assert(key.pickup > lastPickup);
    assert(key.id && ids.insert(key.id).second);
    lastPickup = key.pickup;
  }
  pengvin_host_api_t api{};
  host = &api;
  static bool found = true, active = false, discovered = false;
  static U expectedStyle = 0;
  api.natives.invoke = [](Word native, const Word *args, size_t count,
                          Word *out, size_t) {
    switch (native) {
    case 0x40E921D099D2C9B5:
      assert(count == 2 && args[0] == 42 && args[1] == 0x707a120f);
      *out = 1;
      break;
    case 0xF812ADA38B08B2CD:
      assert(count == 3 && args[0] == 42 &&
             (args[1] == 0x9ada7cc9 || args[1] == photoPin.sprite ||
              args[1] == 0xe33231c4 || args[1] == 0x4a9bc367));
      break;
    case MODEL:
      *out = args[0] == 123 ? 0x330de6c9bd1b2420ULL : 0;
      break;
    case BLIP_COORDS: {
      assert(count == 2 && args[0] == 77);
      Position p{1, 2, 3, 0};
      memcpy(out, &p, sizeof p);
      break;
    }
    case 0xDDBB343E2839E45E:
      assert(args[0] == 42 && (args[1] == 123 || args[1] == 0x138b769a ||
                               args[1] == boardTitle || args[1] == tagTitle));
      break;
    case 0xF57F32D06A5B1F7F:
      *out = 77;
      break;
    case NAME:
      *reinterpret_cast<U *>(args[1]) = 123;
      *out = 1;
      break;
    case CATEGORY:
      *reinterpret_cast<U *>(args[1]) = 999;
      *out = 1;
      break;
    case DISCOVERED:
      *out = discovered;
      break;
    case 0xBCB25652C4E6398B:
      *out = 0;
      break;
    case FOUND:
      *out = found;
      break;
    case ADD:
      if (expectedStyle)
        assert(args[0] == expectedStyle);
      assert(!active && count == 3 && args[1] == 0x400000003f800000 &&
             args[2] == 0x40400000);
      active = true;
      *out = 42;
      break;
    case EXISTS:
      assert(args[0] == 42);
      *out = active;
      break;
    case REMOVE:
      assert(active && *(Word *)args[0] == 42);
      *(Word *)args[0] = 0;
      active = false;
      break;
    default:
      return false;
    }
    return true;
  };
  expectedStyle = cardPin.style;
  Item item{123, Card, {1, 2, 3, 0}};
  syncItem(item, false);
  assert(!active);
  found = false;
  syncItem(item, false);
  syncItem(item, false);
  assert(active);
  found = true;
  syncItem(item, false);
  assert(!active);
  found = false;
  syncItem(item, false);
  assert(active);
  syncItem(item, true);
  expectedStyle = 0;
  assert(!active);
  for (auto s : seeds)
    assert(classify(0, s.key) == s.kind);
  for (auto name : {"store", "robbery", "kenton_treasure_dive"})
    assert(!classify(hash(name), 0));

  assert(!classify(0, 0xbd1b2420));
  api.log = [](uintptr_t, pengvin_log_level_t, pengvin_utf8_t) {};
  for (auto set : cardSets)
    assert(classify(set.category, 0) == Card);
  api.memory.read = [](uintptr_t a, uint8_t *out, size_t n) {
    memcpy(out, (void *)a, n);
    return true;
  };
  testInterior();
  Position xyz{1, 2, 3, 0}, pos{};
  size_t known = 0;
  for (auto key : cardKeys)
    if (cardPosition(key.id, pos)) {
      ++known;
      assert(std::isfinite(pos.x) && std::isfinite(pos.y) &&
             std::isfinite(pos.z));
    }
  for (auto key : cardKeys) {
    auto match = findPickup(key.pickup);
    assert(match && match->id == key.id && isPickupId(key.id));
  }
  assert(!findPickup(0) && !isPickupId(0));
  static constexpr Collection sample[] = {collections[0],
                                          {Meteor, 42, {99}, {}, {}, nullptr}};
  static constexpr auto mixed = makeMenu<sample>();
  static_assert(!mixed.back().parent() &&
                mixed.back().owner->groupTitle(123) == 42 &&
                mixed.back().owner->icon().style == 99);
  static_assert(showPickup({explorationRoot, 42}, 42, mixed));
  static_assert(!showPickup({explorationRoot, 42}, cardSets[0].title, mixed));
  static_assert(!showPickup({explorationRoot, cardsTitle}, 42, mixed));
  assert(known == 480 && !cardPosition(0, pos));
  assert(cardPosition(0x351ae1d5, pos) && fabs(pos.x + 1837.941040f) < 0.001f &&
         fabs(pos.y + 2879.461426f) < 0.001f &&
         fabs(pos.z - 5.136060f) < 0.001f);
  assert(cardPosition(0xdc287a59, pos) && fabs(pos.x + 4575.364746f) < 0.001f &&
         fabs(pos.y + 3234.440430f) < 0.001f &&
         fabs(pos.z - 8.724016f) < 0.001f);
  assert(cardPosition(0x2ea8a406, pos) && fabs(pos.z - 38.636f) < 0.001f);
  assert(cardPosition(0xdacfae14, pos) && fabs(pos.x + 4269.187f) < 0.01f);
  assert(cardPosition(0x5140ad28, pos) && fabs(pos.y + 1417.975f) < 0.01f);
  found = false;
  api.memory.write = [](uintptr_t a, const uint8_t *src, size_t len) {
    memcpy((void *)a, src, len);
    return true;
  };
  Word data[16] = {}, object[2] = {0, (Word)data};
  Node node{123, 0, (Word)object, 0};
  Word chain = (Word)&node;
  current = {(Word)&chain, 1, 0};
  static_assert(showPickup({explorationRoot, meteorTitle}, meteorTitle));
  static_assert(!showPickup({explorationRoot, meteorTitle}, flamingoTitle));
  static_assert(showPickup({explorationRoot, flamingoTitle}, flamingoTitle));
  static_assert(
      showPickup({explorationRoot, meteorTitle, 0xf16400ac}, meteorTitle));
  static_assert(
      showPickup({explorationRoot, flamingoTitle, fieldLabel(Flamingo, 18)},
                 flamingoTitle));
  static_assert(
      !showPickup({explorationRoot, meteorTitle, 0xf16400ac}, flamingoTitle));
  static_assert(collectionFor(Meteor)->icon().palette[0] == 0x64d4ff);
  static_assert(collectionFor(Flamingo)->icon().palette[1] == 0xb665ff);
  static_assert(collectionFor(Meteor)->icon().palette[1] == 0x64d4ff);
  static_assert(collectionFor(Flamingo)->pin.palette[1] == 0xb665ff);
  static_assert(collectionFor(Meteor)->icon().sprite == 0x4a9bc367);
  static_assert(collectionFor(Flamingo)->icon().sprite == 0xe33231c4);
  static_assert(collectionFor(Flamingo)->icon().palette[0] ==
                cardPin.palette[0]);
  static_assert(cardPin.palette[0] == 0x111111);
  static_assert(fieldLabel(Meteor, meteorCount) != fieldLabel(Flamingo, 1));
  auto checkField = [&](Kind kind, U category, U id, U number, float x,
                        const PickupSettings *settings) {
    auto owner = collectionFor(kind);
    assert(owner && owner->pin.settings == settings);
    node.id = id;
    data[6] = category;
    bucket = 0;
    audit.start();
    scan(current);
    assert(items.size() == 1 && items.front().kind == kind &&
           items.front().setTitle == owner->title);
    assert(items.front().label == fieldLabel(kind, number) &&
           fabs(items.front().pos.x - x) < 0.001f);
    items.clear();
  };
  checkField(Meteor, 0x364e85a0, 0x8970b320, 124, -671.973633f,
             &meteorSettings);
  checkField(Meteor, 0x364e85a0, 0x17db0e75, 281, -4084.771f, &meteorSettings);
  checkField(Meteor, 0x6f99fad6, 0xe7996c30, 233, -9682.959961f,
             &meteorSettings);
  checkField(Meteor, 0x6f99fad6, 0x3d3c36d9, 304, -8774.171875f,
             &meteorSettings);
  checkField(Meteor, 0x6f99fad6, 0x8a694f28, 312, -2810.858643f,
             &meteorSettings);
  auto duplicate = node;
  duplicate.id = 0xbb37d528;
  node.next = Word(&duplicate);
  checkField(Meteor, 0x364e85a0, 0xbb37d528, 168, -8797.083008f,
             &meteorSettings);
  node.next = 0;
  checkField(Flamingo, 0x66d7b9dd, 0x078f29e6, 18, -4074.216f,
             &flamingoSettings);
  node.id = 123;
  data[6] = 0;
  bucket = 0;
  audit.start();
  scan(current);
  assert(audit.matched == 1 && items.empty());
  LocationGroup group{};
  group.slots[0].id = 77;
  group.slots[0].anchors = 1;
  Word runtime[16] = {123};
  group.slots[0].runtime = (Word)runtime;
  group.control[0] = 77;
  Word manager[] = {1, (Word)&group};
  api.title_base = (Word)manager - 0x9e25070;
  audit.inspectLocations();
  assert(audit.done && audit.locations == 1 && items.size() == 1 &&
         items[0].kind == Card);
  syncItem(items[0], false);
  assert(active);
  found = true;
  syncItem(items[0], false);
  assert(!active);
  items.clear();
  audit.start();
  audit.unresolved[123] = Card;
  group.slots[0].anchors = 2;
  audit.inspectLocations();
  assert(audit.valid == 2 && items.empty());

  U definition[14] = {};
  U entry[] = {0xf9bfc9a0, 0x138b769a};
  Word attrs[] = {0x200000020ULL, (Word)entry};
  Word pointer = (Word)attrs;
  memcpy(definition + 8, &pointer, 8);
  runtime[4] = 0x1ffff;
  group.slots[0].definition = (Word)definition;
  group.slots[0].anchors = 1;
  U stylesObserved[] = {0xaea37e8c, 0x3dc87852, 0x6aaf43c2};
  U typesObserved[] = {0x3b6ac10a, 0x5b4a5d72, 0x5b753520};
  for (int j = 0; j < 3; j++) {
    items.clear();
    audit.start();
    definition[2] = typesObserved[j];
    expectedStyle = stylesObserved[j];
    discovered = true;
    audit.inspectLocations();
    assert(items.size() == 1 && audit.known[j] == 1);
    syncItem(items[0], false);
    assert(!active);
    discovered = false;
    syncItem(items[0], false);
    assert(active && audit.named == 1 && runtime[5] == 0 && runtime[7] == 0);
    discovered = true;
    syncItem(items[0], false);
    assert(!active);
    pengvin_regs_t regs{};
    U flags = 0;
    regs.rbx = (Word)&flags;
    regs.rsp = regs.rbx - 0xac;
    regs.r14 = (Word)&group.slots[0].definition;
    displayLocations(0, &regs);
    assert(flags == 1 && group.slots[0].fields[2] == 0);
    spotSettings[j].enabled = false;
    displayLocations(0, &regs);
    assert(flags == 0);
    spotSettings[j].enabled = true;
    flags = 1;
    group.slots[0].fields[2] = 1;
    displayLocations(0, &regs);
    assert(flags == 1 && group.slots[0].fields[2] == 1);
    group.slots[0].fields[2] = 0;
    flags = 4;
    displayLocations(0, &regs);
    assert(flags == 4);
    Word context[38] = {};
    context[37] = (Word)&group.slots[0].definition;
    Word base = (Word)context - 0x9e254c0;
    U choices[] = {0, 0, 0, 0, 100, 200};
    regs.r8 = (Word)context;
    regs.rcx = (Word)choices;
    regs.ret = base + 0x51d2a16;
    selectLocationRule(base, &regs);
    assert(regs.rcx == (Word)choices + 4 && group.slots[0].fields[2] == 0);
    regs.rcx = (Word)choices;
    group.slots[0].fields[2] = 1;
    selectLocationRule(base, &regs);
    assert(regs.rcx == (Word)choices);
    group.slots[0].fields[2] = 0;
    regs.ret++;
    selectLocationRule(base, &regs);
    assert(regs.rcx == (Word)choices);
    regs.ret--;
    definition[2] = 0;
    selectLocationRule(base, &regs);
    assert(regs.rcx == (Word)choices);
    flags = 0;
    displayLocations(0, &regs);
    assert(flags == 0);
    discovered = false;
    runtime[5] = 42ULL << 32;
    active = true;
    syncItem(items[0], false);
    assert(items[0].handle == 0 && active);
    runtime[5] = 0;
    active = false;
  }

  items.clear();
  definition[0] = 77;
  for (size_t j = 0; j < std::size(explorationNames); ++j) {
    audit.start();
    definition[2] = j < billboards ? explorationTypes[j] : 0;
    entry[1] = j == billboards ? 0xa7e9d8ca : 0;
    discovered = false;
    audit.inspectLocations();
    assert(items.empty() && audit.exploration[j].pins.size() == 1);
    auto &pin = audit.exploration[j].pins.front();
    assert(!gamePin(pin));
    runtime[5] = 42ULL << 32;
    assert(gamePin(pin));
    audit.logExploration();
    runtime[5] = 0;
    pengvin_regs_t regs{};
    U flags = 0;
    regs.rbx = (Word)&flags;
    regs.rsp = regs.rbx - 0xac;
    regs.r14 = (Word)&group.slots[0].definition;
    displayLocations(0, &regs);
    assert(flags == 1 && group.slots[0].fields[2] == 0);
    Word context[38] = {};
    context[37] = regs.r14;
    Word base = (Word)context - 0x9e254c0;
    regs.r8 = (Word)context;
    regs.ret = base + 0x51d2a16;
    regs.rcx = 100;
    selectLocationRule(base, &regs);
    assert(regs.rcx == 104);
    group.slots[0].fields[2] = 1;
    selectLocationRule(base, &regs);
    assert(regs.rcx == 104);
    group.slots[0].fields[2] = 0;
  }
  audit.start();
  assert(!trackLocation((Word)definition));
  for (auto k : aholTypes) {
    definition[2] = k;
    assert(trackLocation((Word)definition));
  }
  assert(hash("underthebridge") == 0x25370910);
  definition[2] = hash("store");
  assert(!trackLocation((Word)definition));

  // The actual sort hook receives a row pointer and its temporary distance.
  U row[8] = {77};
  pengvin_regs_t sort{};
  sort.rbx = sort.rdx = (Word)row;
  sort.rbp = 219;
  group.slots[0].fields[2] = 1;
  sortLegend(api.title_base, &sort);
  assert(sort.rbp == 219);
  for (auto type : {0x6bc98fe6u, 0xa197ef2bu, 0xc4efaeb9u, 0x89a2bc0bu}) {
    definition[2] = type;
    sort.rbp = 219;
    group.slots[0].fields[2] = 0;
    sortLegend(api.title_base, &sort);
    assert(sort.rbp == 219);
    group.slots[0].fields[2] = 1;
    sortLegend(api.title_base, &sort);
    assert(sort.rbp == 100219 && row[0] == 77);
  }
  alignas(16) U markers[2][84] = {};
  Word pool[] = {(Word)markers, (2ULL << 32) | 0x150};
  auto &marker = markers[1];
  Word self = (Word)marker;
  memcpy(marker + 20, &self, 8);
  marker[80] = 0x112;
  marker[60] = 0xfff9f9f9;
  marker[61] = 0x88f9f9f9;
  marker[62] = 0xff556677;
  colorPin((Word)pool, 0x111, false);
  assert(marker[60] == 0xfff9f9f9);
  colorPin((Word)pool, 0x112, false);
  assert(marker[60] == 0xfff7a0c6 && marker[61] == 0x88f7a0c6 &&
         marker[62] == 0xff556677);
  colorPin((Word)pool, 0x112, false);
  assert(marker[70] == 1);
  colorPin((Word)pool, 0x112, true);
  assert(marker[60] == 0xfff9f9f9 && marker[61] == 0x88f9f9f9 &&
         marker[70] == 2);

  marker[34] = cardPin.style;
  marker[64] = cardPin.sprite;
  stylePin((Word)pool, 0x111, cardPin);
  assert(marker[70] == 2);
  stylePin((Word)pool, 0x112, cardPin);
  assert(marker[60] == 0xff111111 && marker[62] == 0xff64d4ff &&
         marker[63] == 0x888888 && marker[61] == 0x8864d4ff &&
         marker[67] == 0x7f7fffff);
  stylePin((Word)pool, 0x112, cardPin);
  assert(marker[70] == 3);
  pengvin_regs_t draw{};
  draw.rsi = self;
  draw.r12 = 0x1200;
  draw.xmm[0][0] = 0x123456783f000000ULL;
  marker[64] = 0xf375e1f2;
  fullPinIcon(0, &draw);
  assert(draw.r12 == 0x1200 && draw.xmm[0][0] == 0x123456783f000000ULL);
  marker[64] = cardPin.sprite;
  fullPinIcon(0, &draw);
  assert(draw.r12 == 0x1201 && draw.xmm[0][0] == 0x123456783f800000ULL);
  assert(photoCategory(0x1889000f) == boardCategory);
  assert(photoCategory(0x793b3ef5) == tagCategory);
  assert(!photoCategory(0x38dcb1b5));
  assert(hash("photoopspuzzumpsu") == tagCategory &&
         hash("photoopspuzzbp") == boardCategory);
  alignas(16) Word field[] = {api.title_base + 0x63ab940, 0x154d9b47,
                              0x400000003f800000, 0x40400000};
  Word fields[] = {(Word)field};
  data[12] = (Word)fields;
  data[13] = 1;
  Item board{0x1889000f, Unknown, {}};
  board.photoTitle = boardTitle;
  assert(photoVector((Word)data, board.pos));
  field[0] = 0;
  assert(!photoVector((Word)data, board.pos));
  expectedStyle = 0xbc921ddd;
  found = false;
  active = false;
  for (int i = 0; i < 5; ++i) {
    syncItem(board, false);
    assert(active);
    syncItem(board, false, 0, false);
    assert(!active && board.available);
  }
  syncItem(board, false);
  assert(active);
  found = true;
  syncItem(board, false);
  assert(!active);
  Item tag{0x793b3ef5, Unknown, {}};
  tag.photoTitle = tagTitle;
  tag.waitingForAnchor = true;
  found = false;
  syncItem(tag, false);
  assert(!active && !tag.attempts);
  tag.id = 77;
  syncItem(tag, false);
  assert(active && !tag.waitingForAnchor);
  syncItem(tag, true);
  assert(!active);
  draw.r12 = 0;
  marker[34] = photoPin.style;
  marker[64] = photoPin.sprite;
  marker[67] = 0;
  stylePin((Word)pool, 0x112, photoPin);
  fullPinIcon(0, &draw);
  assert(draw.r12 == 1 && marker[67] == 0x7f7fffff);
  forgetPin(0x112);
  draw.r12 = 0;
  fullPinIcon(0, &draw);
  assert(!draw.r12);

  static std::unordered_map<Word, pengvin_hook_callback_fn> hooks;
  api.hooks.stage_entry = [](uintptr_t, uintptr_t, const uint8_t *, size_t,
                             pengvin_hook_callback_fn before,
                             pengvin_hook_callback_fn, uintptr_t user,
                             const uint64_t *) {
    hooks[user] = before;
    return true;
  };
  api.hooks.stage_call = [](uintptr_t, uintptr_t, uintptr_t,
                            pengvin_hook_callback_fn before,
                            pengvin_hook_callback_fn, uintptr_t user,
                            const uint64_t *, bool skippable) {
    assert(skippable == (user != 0));
    hooks[user] = before;
    return true;
  };
  stagePickupMenu();
  assert(hooks.size() == 13);
  Word roots[10][5]{}, sections[3][5]{}, collectors[2][5]{};
  Word layout[15] = {0xa0000000aULL, (Word)roots};
  pengvin_regs_t regs{};
  regs.rdx = (Word)layout;
  hooks.at(0)(0, &regs);
  assert(regs.rdx == (Word)layout);
  roots[8][0] = explorationRoot;
  roots[8][1] = 0x300000003ULL;
  roots[8][2] = (Word)sections;
  sections[1][0] = 0x3f405da7;
  sections[1][1] = 0x200000002ULL;
  sections[1][2] = (Word)collectors;
  hooks.at(0)(0, &regs);
  assert(regs.rdx != (Word)layout && sections[1][1] == 0x200000002ULL);
  Word branch = readAt<Word>(readAt<Word>(regs.rdx + 8) + 8 * 40 + 16);
  Word cardsNode = readAt<Word>(branch + 40 + 16) + 80;
  assert(readAt<U>(cardsNode) == cardsTitle &&
         readAt<U>(cardsNode + 12) == std::size(cardSets));
  for (size_t i = 0; i < std::size(cardSets); ++i) {
    regs.r9 = readAt<U>(readAt<Word>(cardsNode + 16) + i * 40);
    hooks.at(0x2b121f1)(0, &regs);
    assert(readAt<U>(regs.rdx + 16) == cardSets[i].title &&
           readAt<U>(regs.rdx + 32) == cardPin.sprite &&
           readAt<U>(regs.rdx + 36) == 0x50a12a3a);
  }
  assert(showPickup({explorationRoot}, cardSets[2].title));
  assert(showPickup({explorationRoot, cardsTitle, cardSets[2].title},
                    cardSets[2].title));
  assert(!showPickup({explorationRoot, cardsTitle, cardSets[1].title},
                     cardSets[2].title));
  assert(!showPickup({explorationRoot, 123, 456}, cardSets[2].title));
  assert(!showPickup({explorationRoot, 0x7ad702e4}, cardSets[2].title));
  assert(!showPickup({explorationRoot, 0x698a24f5}, cardSets[2].title));
  Word managerAddr = (Word)pool;
  api.title_base = Word(&managerAddr) - 0x7bc6828;
  regs.rdi = self;
  marker[34] = cardPin.style;
  for (auto kind : {Meteor, Flamingo}) {
    const auto &owner = *collectionFor(kind);
    regs.rsi = Word(&owner.title);
    marker[64] = owner.pin.sprite;
    hooks.at(0x2b1be5c)(0, &regs);
    U frame[28]{};
    auto draw = frame + 24;
    regs.rsp = Word(frame);
    regs.r15 = self;
    draw[0] = 0x8f8e8f11;
    draw[1] = 0;
    draw[2] = owner.pin.sprite;
    hooks.at(0x2a74000)(0, &regs);
    assert(draw[0] == (kind == Meteor ? 0x75075276u : 0x8f8e8f11u));
    assert(draw[1] == (kind == Meteor ? 0x75075276u : 0x370af0f8u));
    assert(draw[2] == owner.pin.sprite);
    draw[1] = 0x75075276;
    draw[2] = cardPin.sprite;
    hooks.at(0x2a74000)(0, &regs);
    assert(draw[1] == 0x75075276);
    marker[80] = 0x113;
    draw[2] = owner.pin.sprite;
    hooks.at(0x2a74000)(0, &regs);
    assert(draw[1] == 0x75075276);
    marker[80] = 0x112;
    // A submenu uses the actual pickup handle, with no legend creation hook.
    expectedStyle = owner.pin.style;
    found = false;
    Item pickup{123, kind, xyz, 0, 0, 123};
    pickup.setTitle = owner.title;
    syncPickup(pickup, 0, {explorationRoot, owner.title, pickup.label});
    assert(pickup.handle == 42);
    regs.r15 = Word(markers[0]);
    markers[0][80] = pickup.handle;
    draw[0] = draw[1] = 0;
    hooks.at(0x2a74000)(0, &regs);
    assert(draw[0] == (kind == Meteor ? 0x75075276u : 0x8f8e8f11u));
    assert(draw[1] == (kind == Meteor ? 0x75075276u : 0x370af0f8u));
    syncItem(pickup, true);
    regs.rsp = regs.r15 = 0;
  }
  regs.rsi = Word(&cardSets[2].title);
  marker[64] = cardPin.sprite;
  marker[60] = 0xff64d4ff;
  marker[67] = 0;
  hooks.at(0x2b1be5c)(0, &regs);
  marker[60] = 0xff64d4ff;
  refreshLegendIcons((Word)pool);
  assert(marker[60] == 0xff111111 && marker[61] == 0x8864d4ff && !marker[67]);
  items.clear();
  items.push_back({123, Card, xyz, 0, 0, 123});
  items.back().setTitle = cardSets[2].title;
  syncItem(items.back(), false, 0, false);
  assert(!active && items.back().available);
  refreshPickupRows();
  regs.rcx = cardSets[2].title;
  hooks.at(0x2b15ad4)(0x2b15ad4, &regs);
  assert(regs.rax == 1 && readAt<U>(regs.rsi + 16) == cardSets[2].title &&
         readAt<U>(readAt<Word>(regs.rsi + 32)) == 123);
  hooks.at(0x2b16307)(0x2b16307, &regs);
  hooks.at(0x2b16422)(0x2b16422, &regs);
  assert(regs.rax == regs.rsi && regs.rdx == regs.rsi);
  regs.rcx = regs.rdi = 123;
  hooks.at(0x2b1ad47)(0x2b1ad47, &regs);
  assert(regs.r8 == 1 &&
         readAt<U>(readAt<Word>(regs.rax + 32)) == cardSets[2].title);
  hooks.at(0x2b1bef2)(0x2b1bef2, &regs);
  assert(regs.r9 == 1 && regs.r8 == regs.rax);
  hooks.at(0x3e94a68)(0, &regs);
  assert(readAt<U>(regs.rax + 4) == 123 &&
         readAt<U>(regs.rax + 8) == cardPin.sprite);
  Position target{};
  regs.rcx = Word(&target);
  regs.rdx = 123;
  hooks.at(0x3cd2450)(0, &regs);
  assert(regs.rax == regs.rcx && target.x == 1 && target.y == 2 &&
         target.z == 3);
  regs.rax = 0;

  U selectedLabel = 123;
  pengvin_regs_t lookup{};
  lookup.rcx = Word(&selectedLabel);
  auto resolve = hooks.at(0x3ce31fe);
  lookup.rax = 99;
  resolve(0, &lookup);
  assert(!lookup.rax);
  items.back().handle = 42;
  active = true;
  refreshPickupRows();
  // A separate legend handle must survive the game's delayed palette reset.
  marker[80] = 0x113;
  regs.rdi = self;
  regs.rsi = Word(&selectedLabel);
  hooks.at(0x2b1be5c)(0, &regs);
  marker[60] = 0xff64d4ff;
  refreshLegendIcons((Word)pool);
  assert(marker[60] == 0xff111111 && marker[61] == 0x8864d4ff);
  assert(showPickup({}, cardSets[2].title));
  auto &card = items.back();
  auto &world = markers[0];
  Word worldSelf = Word(world);
  memcpy(world + 20, &worldSelf, 8);
  world[80] = 42;
  world[34] = cardPin.style;
  world[64] = cardPin.sprite;
  U styles[] = {cardPin.style, cardPin.modifier, 0xb9dc88a0};
  Word list = Word(styles);
  world[17] = 3;
  memcpy(world + 18, &list, 8);
  for (auto path :
       {LegendPath{},
        LegendPath{explorationRoot, cardsTitle, cardSets[1].title},
        LegendPath{explorationRoot}, LegendPath{123},
        LegendPath{explorationRoot, cardsTitle, card.setTitle}, LegendPath{}}) {
    syncPickup(card, Word(pool), path);
    assert(card.handle == 42 && active);
    assert(styles[0] ==
           (showPickup(path, card.setTitle) ? explorationFilter : 0));
    assert(styles[1] == cardPin.modifier && styles[2] == 0xb9dc88a0);
    assert(world[34] == cardPin.style && world[60] == 0x111111);
  }
  // New handles have no reliable distance on their creation frame.
  world[42] = 0xff00;
  world[66] = 0;
  stylePin(Word(pool), 42, cardPin, &card.startupMask, true);
  assert(!world[42] && card.startupMask == 0xff);
  syncPickup(card, Word(pool), {123});
  assert(world[42] == 0xfa00 && !card.startupMask && !styles[0]);
  // Radar visibility is independent of category, zoom and other mask bits.
  world[42] = 0xa500;
  world[66] = std::bit_cast<U>(153.f * 153.f);
  syncPickup(card, Word(pool), {});
  assert(world[42] == 0xa000); // map focus alone
  styles[2] = 0x3900f5cf;
  syncPickup(card, Word(pool), {});
  assert(world[42] == 0xa100); // Preserve the native compass bit when clear.
  cardSettings.quick.metres = 200;
  cardSettings.radar.metres = 0;
  syncPickup(card, Word(pool), {});
  assert(world[42] == 0xa500); // destination survives zero minimap range
  cardSettings.quick.metres = 50;
  cardSettings.radar.metres = 100;
  world[17] = 2;
  syncPickup(card, Word(pool), {});
  assert(world[42] == 0xa000 && card.handle == 42);
  syncPickup(card, Word(pool), {explorationRoot});
  assert(world[42] == 0xa000 && styles[0] == explorationFilter);
  assert(world[67] == 0x7f7fffff);
  world[66] = std::bit_cast<U>(100.f * 100.f);
  syncPickup(card, Word(pool), {});
  assert(world[42] == 0xa100);
  world[42] |= 0x0800; // Preserve the native compass bit when set.
  world[66] = std::bit_cast<U>(50.f * 50.f);
  syncPickup(card, Word(pool), {});
  assert(world[42] == 0xad00 && card.handle == 42);
  expectedStyle = cardPin.style;
  cardSettings.enabled = false;
  syncPickup(card, Word(pool), {});
  assert(!card.handle && !card.available);
  cardSettings.enabled = true;
  syncPickup(card, Word(pool), {});
  assert(card.handle == 42 && card.available);
  world[80] = 43;
  syncPickup(card, Word(pool), {123});
  assert(styles[0] == explorationFilter);
  refreshPickupRows();
  resolve(0, &lookup);
  assert(lookup.rax == 42);
  selectedLabel = 456;
  resolve(0, &lookup);
  assert(!lookup.rax);
  selectedLabel = 123;
  found = true;
  syncPickup(items.back(), 0, {123});
  assert(!active && !items.back().handle);
  refreshPickupRows();
  regs.rsi = 0;
  hooks.at(0x2b15ad4)(0x2b15ad4, &regs);
  assert(!regs.rsi);
  resolve(0, &lookup);
  assert(!lookup.rax);
  regs.rcx = 123;
  hooks.at(0x3e94a68)(0, &regs);
  assert(!regs.rax);

  // The cursor must follow the selected row even within a single set.
  items.clear();
  for (U i = 0; i < 2; ++i) {
    Item card{100 + i, Card, {float(100 + i), 2, 3, 0}, 42 + i, 0, 500 + i};
    card.available = true;
    card.setTitle = cardSets[2].title;
    items.push_back(card);
  }
  refreshPickupRows();
  for (U i : {0u, 1u, 0u}) {
    selectedLabel = 500 + i;
    resolve(0, &lookup);
    assert(lookup.rax == 42 + i);
    regs.rcx = Word(&target);
    regs.rdx = selectedLabel;
    hooks.at(0x3cd2450)(0, &regs);
    assert(target.x == 100 + i);
  }
}
