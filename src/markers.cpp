#include "collections.hpp"
#include "legend.hpp"
#include "registry.hpp"

namespace guide {
constexpr const char *styles[] = {"",
                                  "blip_style_objective",
                                  nullptr,
                                  "blip_style_friendly",
                                  "blip_style_companion",
                                  "blip_style_temporary_vehicle"};
static PinStyle pinStyleFor(const Item &item) {
  if (item.photoTitle)
    return photoPin;
  if (auto c = collectionFor(item.kind))
    return c->pin;
  return PinStyle{item.locationStyle ? item.locationStyle
                                     : hash(styles[item.kind])};
}
U addPin(Word manager, const PinStyle &style, Position position, U label) {
  auto [x, y, z, w] = position;
  U handle{}, ignored{};
  if (!call(ADD,
            {style.style,
             std::bit_cast<U>(x) | (Word(std::bit_cast<U>(y)) << 32),
             std::bit_cast<U>(z)},
            handle) ||
      !handle)
    return 0;
  ++audit.created;
  if (style.modifier)
    call(0x40E921D099D2C9B5, {handle, style.modifier}, ignored);
  if (style.sprite)
    call(0xF812ADA38B08B2CD, {handle, style.sprite, 0}, ignored);
  if (label && call(0xDDBB343E2839E45E, {handle, label}, ignored))
    ++audit.named;
  if (manager && style.sprite)
    stylePin(manager, handle, style);
  return handle;
}
void syncItem(Item &item, bool clearing, Word manager, bool visible) {
  if (item.photoTitle)
    visible &=
        explorationSettings[item.photoTitle == boardTitle ? billboards : 6]
            .enabled.load();
  if (item.locationStyle)
    for (size_t i = 0; i < std::size(spots); ++i)
      if (item.locationStyle == spots[i].style)
        visible &= spotSettings[i].enabled.load();
  U result;
  if (item.handle) {
    if (!call(EXISTS, {item.handle}, result))
      return;
    if (!result) {
      forgetPin(item.handle);
      item.handle = 0;
    }
  }
  if (!clearing &&
      !call(item.locationStyle ? DISCOVERED : FOUND, {item.id}, result))
    return;
  if (!clearing && item.photoTitle && !result) {
    LocationSlot slot{};
    bool linked = lookupRow(host->title_base, item.id, slot) && slot.runtime &&
                  slot.anchors == 1;
    if (linked && readAt<U>(slot.runtime + 44))
      result = 1;
    else if (item.waitingForAnchor) {
      if (!linked || !anchorPosition(item.id, 0, item.pos))
        return;
      item.waitingForAnchor = false;
      report("photo id=%08x acquired location anchor", item.id);
    }
    if (!result && item.handle && manager && visible)
      colorPin(manager, item.handle, false);
  }
  if (!clearing && item.locationStyle && !result && gamePin(item))
    result = 1;
  item.available = !clearing && !result;
  if (!item.available || !visible) {
    if (item.handle) {
      alignas(16) Word cell[2] = {item.handle, 0};
      if (call(REMOVE, {(Word)cell}, result) && !cell[0]) {
        forgetPin(item.handle);
        item.handle = 0;
        if (item.available && !visible)
          item.attempts = 0;
        audit.removed++;
      }
    }
  } else if (!item.handle) {
    if ((item.locationStyle || item.photoTitle) && item.attempts >= 3)
      return;
    if (item.locationStyle || item.photoTitle)
      ++item.attempts;
    if (item.waitingForAnchor)
      return;
    auto style = pinStyleFor(item);
    U label = item.photoTitle ? item.photoTitle : item.label;
    if (item.locationStyle && !label)
      call(0xBCB25652C4E6398B, {item.id, 0}, label);
    item.handle = addPin(manager, style, item.pos, label);
    if (!item.handle && ++audit.failures <= 4)
      report("blip creation failed id=%08x style=%08x", item.id, style.style);
  } else if (manager) {
    auto style = pinStyleFor(item);
    if (style.sprite)
      stylePin(manager, item.handle, style);
  }
}
} // namespace guide
