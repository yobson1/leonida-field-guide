#pragma once
#include "game.hpp"

namespace guide {
enum Kind { Unknown, Meteor, Card, Magazine, Jump, Car, Flamingo };
struct Item {
  U id;
  Kind kind;
  Position pos;
  U handle = 0;
  // Nonzero only for discoverable-location pins. These IDs belong to a
  // different namespace from COLLECTABLE and must never be passed to FOUND.
  U locationStyle = 0;
  U label = 0;
  Word table = 0, slot = 0;
  U attempts = 0;
  U photoTitle = 0;
  bool waitingForAnchor = false;
  U setTitle = 0;
  bool available = false;
  uint8_t startupMask = 0;
};
struct Node {
  U id, pad;
  Word object, next;
};
struct Table {
  Word buckets;
  U count, pad;
};
constexpr U tagCategory = 0xeda00091, boardCategory = 0x96b35bdd;
constexpr U tagTitle = 0xe5091987, boardTitle = 0x133f590c;

extern std::vector<Item> items;
extern Table current;
extern U bucket;
Kind classify(U category, Word model);
void scan(Table table);
void syncItem(Item &item, bool clearing, Word manager = 0, bool visible = true);
U photoCategory(U id);
bool photoVector(Word data, Position &pos);

} // namespace guide
