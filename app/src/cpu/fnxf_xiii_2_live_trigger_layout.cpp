// fnxf_xiii_2 (2026-11-18, fnxf_xiii_2_switch_live_trigger): the Live Trigger choice (GuiLiveEventActionSelector, the
// layout gr_live_trg of gui/resident/system.x360.xgr) in the Switch's places: X at the top, Y on the left, A on the
// right, B at the bottom (the 360's: Y top, X left, B right, A bottom).
//
// The layout's four groups, each an option's text and its button picture: 19C on the left (sprite 0x85, the sheet's
// X at 25,25), 19D on the right (0x82, B at 0,0), 19E at the top (0x83, Y at 0,25), 1A0 at the bottom (0x86, A at
// 25,0); button_set01 is FF XIII-2's 128x128 sheet (B A / Y X), already the Switch's letters
// (fnxf_xiii_2_switch_buttons.cpp). The game puts an option in the group of its button and picks it when that button
// is pressed: sub_824D4EC0 turns the pad's bits into the button's number (0x80 -> 0, 0x20 -> 1, 0x40 -> 2,
// 0x10 -> 3) and gives it to the selector, sub_82619468 (this, button, result *), through sub_82598368 and
// sub_825A5E00; sub_82619468 and sub_826193A0 map an option's button number to its group (0 -> child 1, 1 -> 3,
// 2 -> 0, 3 -> 2). The numbers 0 / 1 are one pair of A / B and 2 / 3 one of X / Y, whichever letter is which.
//
// So, without moving anything: each group's picture becomes its partner's (X <-> Y, A <-> B: the four sprites' parts
// of the sheet, in the layout as it is loaded), and the selector gets the partner's number of the button pressed
// (0 <-> 1, 2 <-> 3). The top group, the Y option's, now shows X and is picked with X, and so on: the options keep
// their places, their buttons are the Switch's in those places.
//
// With input_xbox_layout (the SDK maps the buttons by position) the 360's places are already the Switch's: off.
#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>

#include <atomic>
#include <cstdint>
#include <cstring>

#include "cpu/fnxf_xiii_2_switch_buttons.h"
#include "cpu/fnxf_xiii_2_wpd_patch.h"

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_switch_live_trigger, true, "Game/Enhancements",
                    "The Live Trigger choice shows its buttons in the Switch's places (X top, Y left, A right, B "
                    "bottom) and picks them with those buttons; off: the 360's places (Y top, X left, B right, A "
                    "bottom). Not used with input_xbox_layout")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DECLARE(bool, input_xbox_layout);  // sdk/src/input/switch/switch_input_driver.cpp

REX_EXTERN(__imp__sub_82619468);  // GuiLiveEventActionSelector: a button pressed (this, button 0-3 or -1, result *)

namespace fnxf_xiii_2 {
namespace {

std::atomic<bool> g_on{false};  // set once the layout's sprites were swapped

uint32_t Le32(const uint8_t *p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
void PutLe32(uint8_t *p, uint32_t v) {
  for (int k = 0; k < 4; ++k)
    p[k] = uint8_t(v >> (8 * k));
}

// gr_live_trg as it is loaded: its four button sprites (the records named button_set01: the sprite's number 12 bytes
// before the name, its part of the sheet x, y 16 and 20 bytes after) each given its partner's part.
void PatchLayout(uint8_t *data, uint32_t size) {
  struct Sprite {
    uint32_t id, x, y;  // the 360's
    uint32_t to_x, to_y;
  };
  static constexpr Sprite kSprites[] = {
      {0x85, 25, 25, 0, 25},   // X (left) -> Y
      {0x83, 0, 25, 25, 25},   // Y (top) -> X
      {0x82, 0, 0, 25, 0},     // B (right) -> A
      {0x86, 25, 0, 0, 0},     // A (bottom) -> B
  };
  static constexpr char kName[] = "button_set01";
  uint8_t *found[4] = {};
  for (uint32_t at = 16; at + 0x20 <= size; at += 16) {
    if (std::memcmp(data + at, kName, sizeof(kName)) != 0)
      continue;
    const uint32_t id = Le32(data + at - 12);
    for (int k = 0; k < 4; ++k)
      if (id == kSprites[k].id) {
        if (found[k] || Le32(data + at + 16) != kSprites[k].x || Le32(data + at + 20) != kSprites[k].y) {
          REXLOG_WARN("[live trigger] gr_live_trg: sprite {:#x} not as expected: left as it is", id);
          return;
        }
        found[k] = data + at;
      }
  }
  for (int k = 0; k < 4; ++k)
    if (!found[k]) {
      REXLOG_WARN("[live trigger] gr_live_trg: sprite {:#x} not found: left as it is", kSprites[k].id);
      return;
    }
  for (int k = 0; k < 4; ++k) {
    PutLe32(found[k] + 16, kSprites[k].to_x);
    PutLe32(found[k] + 20, kSprites[k].to_y);
  }
  g_on.store(true, std::memory_order_release);
  REXLOG_INFO("[live trigger] the choice's buttons in the Switch's places (X top, Y left, A right, B bottom)");
}

}  // namespace

void LiveTriggerLayoutInit() {
  if (!REXCVAR_GET(fnxf_xiii_2_switch_live_trigger) || !SwitchButtonsActive() || REXCVAR_GET(input_xbox_layout))
    return;
  WpdPatchRegister("gr_live_trg", "ykd", PatchLayout);
}

}  // namespace fnxf_xiii_2

extern "C" REX_FUNC(sub_82619468) {
  // The partner's number of the button pressed (0 <-> 1, 2 <-> 3), once the pictures are the partners'.
  const int32_t button = ctx.r4.s32;
  if (button >= 0 && button <= 3 && fnxf_xiii_2::g_on.load(std::memory_order_acquire))
    ctx.r4.u64 = uint64_t(button ^ 1);
  __imp__sub_82619468(ctx, base);
}
