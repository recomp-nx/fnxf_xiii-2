// fnxf_xiii_2 (2026-11-20, fnxf_xiii_2_switch_cinematic): the Cinematic Action prompts (the cutscenes' button presses)
// as black buttons with white letters (not the Xbox's coloured ones).
//
// The prompt's button is drawn from cinema_parts02 (gui/resident/system.x360.xgr: 256x256 DXT5, tiled): a white disc
// (176, 1, 68x68) and the letters X (62, 150), A (115, 150), B (62, 203), Y (115, 203), 52x52 each, all white;
// the layout gr_cinematic colours them with the animations red / green / blue / yellow (the 360's B / A / X / Y:
// channel tracks 9, 10, 11, keys of { frame, value, ... }; e.g. red's disc 1, 0.5, 0.5, its glow 2.0, 0.8, 0.8).
//
// So: the four colour animations become grey (each key the largest of its three channels: the brightness kept, the
// hue gone), and the sheet's disc is made black under the game's white letters as the texture is uploaded (only the
// colour half of the DXT5 blocks it covers; its shape, the alpha, stays the game's), whatever the console's
// theme. The letters stay where they are (the buttons are read by letter already).
#include <rex/cvar.h>
#include <rex/logging.h>

#include <xxhash.h>

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "cpu/fnxf_xiii_2_switch_buttons.h"
#include "cpu/fnxf_xiii_2_wpd_patch.h"

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_switch_cinematic, true, "Game/Enhancements",
                    "Cinematic Action prompts show black buttons with white letters (not the Xbox's coloured ones). "
                    "Needs fnxf_xiii_2_switch_buttons")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace fnxf_xiii_2 {
namespace {

constexpr uint64_t kSheetHash = 0x6C7FB3ED89439F4Full;  // cinema_parts02's data (the release's system.x360.imgb)
constexpr uint32_t kFmtDxt45 = 20;                      // GpuTextureFormat::FmtDXT4_5

struct Rect {
  uint32_t x, y, w, h;
};
// fnxf_xiii_2 (2026-11-20): the button's disc is the large white circle (sprite 3 at 176, 1, 68x68: the layout's only
// user of it is element 0x4 in group 0x72, coloured by red / green / blue / yellow 0.8 / 0.3 / 0.3 and so on), not the
// plain disc at 1, 149 (sprite 5: no element of the layout draws it). The letters are groups 0x0 / 0x2b / 0x32 / 0x39
// (B / A / Y / X, coloured 2.0 / 0.8 / 0.8 and so on: made grey, 2.0, white). Found from the layout's node table.
constexpr Rect kDisc = {176, 1, 68, 68};
constexpr Rect kLetters[] = {{62, 150, 52, 52}, {115, 150, 52, 52}, {62, 203, 52, 52}, {115, 203, 52, 52}};

bool g_active = false;

uint32_t Le32(const uint8_t *p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
void PutLe32(uint8_t *p, uint32_t v) {  // the indices
  for (int k = 0; k < 4; ++k)
    p[k] = uint8_t(v >> (8 * k));
}

// The colour animations' channel keys, as the layout is loaded: anim record = name[16], track count, 1, length, 0,
// the tracks' offsets (from the entry's start); track = type, 0, key count, 0, the keys' offsets; key = frame, value.
void PatchLayout(uint8_t *data, uint32_t size) {
  static constexpr const char *kNames[] = {"red", "green", "blue", "yellow"};
  uint32_t anims = 0;
  for (uint32_t at = 16; at + 48 <= size; at += 16) {
    bool named = false;
    for (const char *name : kNames) {
      const size_t n = std::strlen(name);
      if (std::memcmp(data + at, name, n) == 0 &&
          std::all_of(data + at + n, data + at + 16, [](uint8_t c) { return c == 0; }))
        named = true;
    }
    if (!named)
      continue;
    const uint32_t tracks = Le32(data + at + 16);
    if (tracks != 3 || at + 32 + 12 > size)
      continue;  // the 1-track ones (type 12) are not colours
    uint32_t track_at[3], keys = 0;
    bool ok = true;
    for (uint32_t t = 0; t < 3 && ok; ++t) {
      track_at[t] = Le32(data + at + 32 + 4 * t);
      ok = track_at[t] + 16 <= size && Le32(data + track_at[t]) == 9 + t;
      const uint32_t n = ok ? Le32(data + track_at[t] + 8) : 0;
      ok = ok && n >= 1 && n <= 16 && (t == 0 || n == keys) && track_at[t] + 16 + 4 * n <= size;
      keys = n;
      for (uint32_t k = 0; ok && k < n; ++k)
        ok = Le32(data + track_at[t] + 16 + 4 * k) + 8 <= size;
    }
    if (!ok) {
      REXLOG_WARN("[cinematic] gr_cinematic: colour animation at {:#x} not as expected: left as it is", at);
      continue;
    }
    for (uint32_t k = 0; k < keys; ++k) {
      float v[3], top = 0.0f;
      for (uint32_t t = 0; t < 3; ++t) {
        std::memcpy(&v[t], data + Le32(data + track_at[t] + 16 + 4 * k) + 4, 4);
        top = std::max(top, v[t]);
      }
      for (uint32_t t = 0; t < 3; ++t)
        std::memcpy(data + Le32(data + track_at[t] + 16 + 4 * k) + 4, &top, 4);
    }
    ++anims;
  }
  REXLOG_INFO("[cinematic] gr_cinematic: {} colour animations made grey", anims);
}

bool In(const Rect &r, uint32_t x, uint32_t y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }

}  // namespace

void CinematicButtonsInit() {
  if (!REXCVAR_GET(fnxf_xiii_2_switch_cinematic) || !SwitchButtonsActive())
    return;
  g_active = true;
  WpdPatchRegister("gr_cinematic", "ykd", PatchLayout);
}

void CinematicButtonsPatch(uint8_t *data, uint32_t format, uint32_t width, uint32_t height, bool tiled) {
  if (!g_active || format != kFmtDxt45 || !tiled || width != 256 || height != 256 ||
      XXH3_64bits(data, 256 * 256) != kSheetHash)
    return;
  // fnxf_xiii_2 (2026-11-20): always a black disc under the white letters (the user's choice; it was the theme's colours:
  // basic black gave a white disc under black letters). The letters-dark branch is kept for a later theme option.
  const bool dark = false;
  const uint8_t rgb[3] = {uint8_t(dark ? 28 : 34), uint8_t(dark ? 28 : 34), uint8_t(dark ? 32 : 38)};
  const uint16_t c0 = uint16_t((rgb[0] >> 3) << 11 | (rgb[1] >> 2) << 5 | (rgb[2] >> 3));
  const auto target = [&](uint32_t x, uint32_t y) {
    if (!dark)
      return In(kDisc, x, y);
    for (const Rect &r : kLetters)
      if (In(r, x, y))
        return true;
    return false;
  };
  uint32_t blocks = 0;
  // The disc (x 176-243, y 1-68: blocks 44-60, 0-17) or the letters (x 62-166, y 150-254: blocks 15-41, 37-63).
  const uint32_t bx0 = dark ? 15 : 44, bx1 = dark ? 42 : 61, by0 = dark ? 37 : 0, by1 = dark ? 64 : 18;
  for (uint32_t by = by0; by < by1; ++by)
    for (uint32_t bx = bx0; bx < bx1; ++bx) {
      uint32_t indices = 0;
      bool any = false;
      for (uint32_t k = 0; k < 16; ++k) {
        if (target(bx * 4 + k % 4, by * 4 + k / 4))
          any = true;
        else
          indices |= 1u << (2 * k);  // the game's white (every other pixel these blocks cover is white)
      }
      if (!any)
        continue;
      // The colour half of the block (bytes 8-15: colour 0, colour 1, the indices, little-endian 16-bit words as the
      // 360 stores them: each word's bytes swapped).
      uint8_t pc[8];
      pc[0] = uint8_t(c0);
      pc[1] = uint8_t(c0 >> 8);
      pc[2] = 0xFF;
      pc[3] = 0xFF;
      PutLe32(pc + 4, indices);
      uint8_t *o = data + size_t(SwitchButtonsTiledOffset(bx, by, 64, 4)) * 16 + 8;
      for (int i = 0; i < 8; i += 2) {
        o[i] = pc[i + 1];
        o[i + 1] = pc[i];
      }
      ++blocks;
    }
  REXLOG_INFO("[cinematic] the Cinematic Action buttons: black with white letters ({} blocks)", blocks);
}

}  // namespace fnxf_xiii_2
