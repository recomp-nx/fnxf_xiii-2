// fnxf_xiii_2 (2026-10-25, fnxf_xiii_2_render_720p): the game's 3D scene at 1280x720 instead of 1024x576 (the boot menu's
// "Resolution").
//
// sub_8272D760 builds the engine's start-up parameters (the CDev framework's, extended by GameMain's sub_82201C90 and
// kept as its singleton at 0x82AAA004): +24/+28 = 1024 x 576, +36/+40 = 1280 x 720, the only place in the code where
// these two sizes are set together. Taken to be the scene's render size and the output's (the game's UI is 1280x720
// and its upscale draw scales the 1024x576 picture to 1280x720). Here +24/+28 become 1280 x 720 right after it.
// A first step, to be confirmed on the console: the log line says what was there and what was written; if the scene
// is still drawn at 1024x576 (the upscale draw's c0 in the log's [upscale] line stays 1024 x 576), the render size is
// taken from elsewhere.
#include <rex/cvar.h>
#include <atomic>
#include <rex/once.h>  // fnxf_xiii_2 (2026-12-28, from mf2_nx)
#include <rex/hook.h>
#include <rex/logging.h>

#include <cstdint>
#include <string>
REXCVAR_DECLARE(bool, log_diagnostics);  // fnxf_xiii_2 (2026-10-25): sdk/src/system/xobject.cpp

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_render_720p, false, "Game/Enhancements",
                    "FF XIII's setting, unused in FF XIII-2 (the boot menu sets it false): FF XIII-2's own 3D scene is "
                    "already 1280x720 (fnxf_xiii_2_render_height = 720, the default)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

// fnxf_xiii_2 (2026-11-07): the scene's height (16:9: 576 = 1024x576, the game's; 720, 900, 1080). Over render_720p.
// fnxf_xiii_2 (2026-11-10): FF XIII-2's own scene is 1280x720 (720, the default); 576 draws it at 1024x576 (less GPU
// work, the game's upscale to the output as in FF XIII). 900 and 1080 read as 720 until their hooks (the EDRAM tiling
// and the render pool below, FF XIII's addresses) are found in FF XIII-2.
REXCVAR_DEFINE_INT32(fnxf_xiii_2_render_height, 720, "Game/Enhancements",
                     "The game's 3D scene height, 16:9: 720 (1280x720, the game's own) or 576 (1024x576, less GPU "
                     "work, upscaled to the output)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

// fnxf_xiii_2 (2026-11-10): for the work on other scene sizes while the boot menu has only 1280x720.
REXCVAR_DEFINE_INT32(fnxf_xiii_2_test_render_height, 0, "Game/Diagnostics",
                     "Test: the scene's height (576, 900, 1080) over the boot menu's; 0: the menu's")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

// fnxf_xiii_2 (2026-11-20): false by default: FF XIII's sizes, the scene at the render size and the output (the GUI, the
// menus, the HUD, the post-processing's composite) at 1280x720; the seam it had is gone (sub_82AF5ED8 below).
REXCVAR_DEFINE_BOOL(fnxf_xiii_2_test_scene_output, false, "Game/Diagnostics",
                    "With another scene size than 1280x720: the start-up parameters' +36/+40 set to it too (the "
                    "renderer's sizes kept equal, as at the game's own 1280x720; the GUI's layout hooks below). Off: "
                    "only +24/+28 (a seam down the middle of the scene)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace fnxf_xiii_2 {
// The scene's height in effect (fnxf_xiii_2_render_height).
uint32_t RenderHeight() {
  // fnxf_xiii_2 (2026-11-10): fnxf_xiii_2_test_render_height (the toml) over the boot menu's (fixed at 720 for now).
  const int32_t test = REXCVAR_GET(fnxf_xiii_2_test_render_height);
  const int32_t h = test ? test : REXCVAR_GET(fnxf_xiii_2_render_height);
  // fnxf_xiii_2 (2026-11-10): 900 and 1080 again (the game sizes its EDRAM tiles itself, sub_8289F0D8; the pool:
  // sub_8225E4E0 below).
  if (h == 900 || h == 1080)
    return uint32_t(h);
  return h == 576 && !REXCVAR_GET(fnxf_xiii_2_render_720p) ? 576u : 720u;
}
}  // namespace fnxf_xiii_2

// fnxf_xiii_2 (2026-11-10): FF XIII-2's start-up parameters, sub_82913BA8 (FF XIII's sub_8272D760: the same stores,
// its tail call sub_82913AE8 FF XIII's sub_8272D6A8): +24/+28 = 1280 x 720 and +36/+40 = 1280 x 720 here. With the
// scene at 576 (fnxf_xiii_2_render_height) +24/+28 become 1024 x 576 right after it, as FF XIII had them. A hypothesis
// until the console shows it: the log's [resolution] line says what was there and what was written, and the
// upscale draw's size whether the game drew its scene at that size.
REX_EXTERN(__imp__sub_82913BA8);

namespace {
uint32_t LoadParam(const uint8_t *base, uint32_t ea) {
  return __builtin_bswap32(*reinterpret_cast<const uint32_t *>(base + ea));
}
void StoreParam(uint8_t *base, uint32_t ea, uint32_t v) {
  *reinterpret_cast<uint32_t *>(base + ea) = __builtin_bswap32(v);
}
}  // namespace

extern "C" REX_FUNC(sub_82913BA8) {
  const uint32_t params = ctx.r3.u32;
  __imp__sub_82913BA8(ctx, base);
  if (!params)
    return;
  const uint32_t w = LoadParam(base, params + 24), h = LoadParam(base, params + 28);
  const uint32_t out_w = LoadParam(base, params + 36), out_h = LoadParam(base, params + 40);
  const uint32_t rh = fnxf_xiii_2::RenderHeight(), rw = rh * 16 / 9;
  if (rh != 720 && w == 1280 && h == 720 && out_w == 1280 && out_h == 720) {
    StoreParam(base, params + 24, rw);
    StoreParam(base, params + 28, rh);
    // fnxf_xiii_2 (2026-11-10, fnxf_xiii_2_test_scene_output): +36/+40 too. The renderer (sub_8290E950) keeps three
    // sizes: +20 the display's (the video mode), +32 these +36/+40, +44 the scene's +24/+28. Its pre-made scene
    // targets are made at +44 (sub_82AFD9B8) but sub_82AF63C8 asks for them at +32: with only +24/+28 changed it found
    // none and the game called through null (FF XIII-2 never ran them apart).
    if (REXCVAR_GET(fnxf_xiii_2_test_scene_output)) {
      StoreParam(base, params + 36, rw);
      StoreParam(base, params + 40, rh);
    }
    REXLOG_INFO("[resolution] start-up parameters at {:08X}: scene {}x{} -> {}x{} (output {}x{} -> {}x{})", params, w,
                h, rw, rh, out_w, out_h, LoadParam(base, params + 36), LoadParam(base, params + 40));
  } else {
    REXLOG_INFO("[resolution] start-up parameters at {:08X}: scene {}x{}, output {}x{}", params, w, h, out_w, out_h);
  }
}

// fnxf_xiii_2 (2026-11-07): GameMain's start-up parameters (sub_82201C90, right after sub_8272D760) give the game's memory
// pools their sizes: +76..+136 its heaps (summed against +140), +144 0xCC00000 (204 MB) of write-combined physical
// memory (MmAllocatePhysicalMemoryEx, protect 0x20000404: textures and render targets), +148 0x600000. A 1920x1080
// scene's targets did not fit in +144 and the field's load waited forever for room (no allocation failed in the
// kernel; a 1600x900 scene fits). Grown before sub_821F37F8 (the next call, then sub_82200BD8) makes the pools.
// 64 MB more left too little guest physical memory for Renut's own 64 MB record heap ("Reserving 67108864 bytes of
// guest physical memory failed"); 32 MB loads the field. 1600x900 needs none (not grown: the memory stays free).
REXCVAR_DEFINE_INT32(fnxf_xiii_2_render_pool_extra_mb, 32, "Game/Enhancements",
                     "With a 1920x1080 scene (fnxf_xiii_2_render_height): this many MB more for the game's render "
                     "target and texture pool (its start-up parameter +144, 204 MB)")
    .range(0, 160)
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

// fnxf_xiii_2 (2026-11-10): FF XIII-2's pools. GameMain's start-up parameters (sub_8225F5E0, FF XIII's sub_82201C90) store
// +156 = 0xEF00000 (239 MB), read by the pool set-up sub_8225E4E0 (FF XIII's sub_82200BD8) at its call of sub_82911730:
// taken to be the render target and texture pool (FF XIII's +144; the kernel's log shows 252 MB of write-combined
// physical memory allocated). A hypothesis until the console shows the allocation grow. Grown before sub_8225E4E0 runs
// for a scene above 1280x720 (fnxf_xiii_2_render_pool_extra_mb): 1600x900 ended at start-up in a call through a null
// function pointer (sub_82890AC0, a scene target from the pre-made list, sub_82AFD338, whose texture at +40 was not
// made), taken to be the pool running out.
REX_EXTERN(__imp__sub_8225E4E0);

extern "C" REX_FUNC(sub_8225E4E0) {
  const uint32_t params = ctx.r3.u32;
  const uint32_t extra = uint32_t(REXCVAR_GET(fnxf_xiii_2_render_pool_extra_mb)) << 20;
  if (params && extra && fnxf_xiii_2::RenderHeight() > 720 && LoadParam(base, params + 156) == 0xEF00000u) {
    StoreParam(base, params + 156, 0xEF00000u + extra);
    REXLOG_INFO("[resolution] the pool at start-up parameter +156: {} MB (+{} MB for the {}-line scene)",
                (0xEF00000u + extra) >> 20, extra >> 20, fnxf_xiii_2::RenderHeight());
  }
  __imp__sub_8225E4E0(ctx, base);
}

// fnxf_xiii_2 (2026-11-10): the 2D layout with another scene size. With the start-up parameters' +36/+40 set to the
// scene size (fnxf_xiii_2_test_scene_output) the renderer's +32/+36 (the object at 0x82EA1784) is the scene's, and
// the 3D frame is right (no seam: only +24/+28 changed left the scene's EDRAM tiles at 640 and a pass in halves). The
// GUI converts its 1280x720 layout with +32/+36 (sub_825BEE00 / sub_825BEEA8, and the getters sub_825BEFA8 /
// sub_825BEFB8): at 1024x576 the HUD was 1.25 times too large, the title's menu off the right edge. These run with
// +32/+36 holding the display's size (+20/+24), restored after.
namespace {
template <void (*Original)(PPCContext &, uint8_t *)>
void WithLayoutSize(PPCContext &ctx, uint8_t *base) {
  const uint32_t r = fnxf_xiii_2::RenderHeight() != 720 ? LoadParam(base, 0x82EA1784u) : 0;
  if (!r) {
    Original(ctx, base);
    return;
  }
  const uint32_t w = LoadParam(base, r + 32), h = LoadParam(base, r + 36);
  StoreParam(base, r + 32, LoadParam(base, r + 20));
  StoreParam(base, r + 36, LoadParam(base, r + 24));
  Original(ctx, base);
  StoreParam(base, r + 32, w);
  StoreParam(base, r + 36, h);
}
}  // namespace

REX_EXTERN(__imp__sub_825BEE00);
REX_EXTERN(__imp__sub_825BEEA8);
REX_EXTERN(__imp__sub_825BEFA8);
REX_EXTERN(__imp__sub_825BEFB8);
extern "C" REX_FUNC(sub_825BEE00) { WithLayoutSize<__imp__sub_825BEE00>(ctx, base); }
extern "C" REX_FUNC(sub_825BEEA8) { WithLayoutSize<__imp__sub_825BEEA8>(ctx, base); }
extern "C" REX_FUNC(sub_825BEFA8) { WithLayoutSize<__imp__sub_825BEFA8>(ctx, base); }
extern "C" REX_FUNC(sub_825BEFB8) { WithLayoutSize<__imp__sub_825BEFB8>(ctx, base); }

// fnxf_xiii_2 (2026-11-20): the scene's EDRAM surfaces. sub_82AF5ED8 makes them (sub_828919D0, sub_82891AE8 and
// sub_82891C68 twice) at the renderer's +32 width and +48 height: the output's width with the scene's height. At
// FF XIII-2's own 1280x720 the two are the same; with a 1024x576 scene and a 1280x720 output (FF XIII's sizes:
// fnxf_xiii_2_test_scene_output false) the scene's 2x MSAA colour and depth were 1280x576, two 640-wide EDRAM tiles,
// and the picture split at x 640. Here they get the scene's width (+44), as FF XIII has them: 1024x576, one tile.
REX_EXTERN(__imp__sub_82AF5ED8);
extern "C" REX_FUNC(sub_82AF5ED8) {
  const uint32_t r = fnxf_xiii_2::RenderHeight() != 720 ? LoadParam(base, 0x82EA1784u) : 0;
  const uint32_t ow = r ? LoadParam(base, r + 32) : 0, sw = r ? LoadParam(base, r + 44) : 0;
  if (!r || !sw || ow == sw) {
    __imp__sub_82AF5ED8(ctx, base);
    return;
  }
  StoreParam(base, r + 32, sw);
  __imp__sub_82AF5ED8(ctx, base);
  StoreParam(base, r + 32, ow);
  static bool logged = false;
  if (!logged) {
    logged = true;
    REXLOG_INFO("[resolution] the scene's EDRAM surfaces at {}x{} (not the output's width {})", sw,
                LoadParam(base, r + 48), ow);
  }
}

// fnxf_xiii_2 (2026-11-10, fnxf_xiii_2_diag_targets): the pre-made scene targets. sub_82AFD338(list, w, h, format,
// multisample) finds an unused target in a list ({object, used} pairs; the object's +16/+20 size, +32 format, +8 bits
// 0x180 multisample); sub_82892A78 makes them (sub_82AFD9B8). At another scene size than 1280x720 a lookup of
// sub_82AF63C8 found none and the game called through null: this logs every lookup that finds none (with the list) and
// every target made.
REXCVAR_DEFINE_BOOL(fnxf_xiii_2_diag_targets, false, "Game/Diagnostics",
                    "Diagnostic: logs the game's pre-made scene targets (made, and lookups that find none)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REX_EXTERN(__imp__sub_82AFD338);
REX_EXTERN(__imp__sub_82892A78);

extern "C" REX_FUNC(sub_82AFD338) {
  static std::atomic<int8_t> on_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool on = rex::OnceFlag(on_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_diag_targets)); });
  const uint32_t list = ctx.r4.u32, w = ctx.r5.u32, h = ctx.r6.u32, fmt = ctx.r7.u32, ms = ctx.r8.u32;
  const uint32_t lr = uint32_t(ctx.lr);
  __imp__sub_82AFD338(ctx, base);
  if (!ctx.r3.u32 && list && fnxf_xiii_2::RenderHeight() != 720) {
    // fnxf_xiii_2 (2026-11-10): the scene targets' two sizes. The renderer (its object at 0x82EA1784, sub_8290E950)
    // keeps the display's size at +20, the start-up parameters' +36/+40 at +32 and their scene size +24/+28 at +44.
    // sub_82AFD9B8 makes the pre-made targets of one list at the +32 size (the post-processing's chain, halved down to
    // 10x6) and of another at the +44 size, but sub_82AF63C8 asks both at +32 (and halves of it): at FF XIII-2's own
    // 1280x720 scene the two are the same, at another a lookup found none and the game called through null at
    // start-up. Setting +36/+40 to the scene size as well moved the 2D layout (the title's menu off the right edge).
    // So a lookup that finds none takes the unused target of that format and multisample whose size is the one asked
    // in the other size (scaled by +44 / +32 or the reverse, 2 pixels either way for the halvings' rounding).
    const uint32_t r = LoadParam(base, 0x82EA1784u);
    if (r) {
      const uint32_t ow = LoadParam(base, r + 32), oh = LoadParam(base, r + 36);
      const uint32_t sw = LoadParam(base, r + 44), sh = LoadParam(base, r + 48);
      const uint32_t b = LoadParam(base, list), e = LoadParam(base, list + 4);
      auto ms_of = [&](uint32_t obj) {
        const uint32_t f = LoadParam(base, obj + 8) & 0x180;
        return f == 0 ? 0u : f == 0x80 ? 1u : f == 0x100 ? 2u : 3u;
      };
      auto near = [](uint32_t a, uint32_t b) { return (a > b ? a - b : b - a) <= 2; };
      uint32_t found = 0, at_found = 0;
      for (int pass = 0; pass < 2 && !found && ow && oh && sw && sh; ++pass) {
        const uint64_t ew = pass == 0 ? uint64_t(w) * sw / ow : uint64_t(w) * ow / sw;
        const uint64_t eh = pass == 0 ? uint64_t(h) * sh / oh : uint64_t(h) * oh / sh;
        for (uint32_t at = b; at && at < e && at - b < 8 * 256; at += 8) {
          const uint32_t obj = LoadParam(base, at);
          if (!obj || base[at + 4] || LoadParam(base, obj + 32) != fmt || ms_of(obj) != ms)
            continue;
          if (near(LoadParam(base, obj + 16), uint32_t(ew)) && near(LoadParam(base, obj + 20), uint32_t(eh))) {
            found = obj;
            at_found = at;
            break;
          }
        }
      }
      if (found) {
        base[at_found + 4] = 1;
        ctx.r3.u64 = found;
        static uint32_t logged = 0;
        if (logged++ < 24)
          REXLOG_INFO("[targets] {}x{} format {} ms {} (from {:08X}): the pre-made {}x{} one", w, h, fmt, ms, lr,
                      LoadParam(base, found + 16), LoadParam(base, found + 20));
      }
    }
  }
  if (!on || ctx.r3.u32)
    return;
  REXLOG_INFO("[targets] none for {}x{} format {} ms {} in list {:08X} (from {:08X}); the list:", w, h, fmt, ms, list,
              lr);
  // The screen object (0x82EA1784, the sizes sub_82AF63C8 / sub_82AFD9B8 read: +32/+36, +44/+48), once.
  static bool screen_logged = false;
  if (!screen_logged) {
    screen_logged = true;
    const uint32_t screen = LoadParam(base, 0x82EA1784u);
    if (screen) {
      std::string words;
      for (uint32_t o = 0; o < 96; o += 4)
        words += fmt::format(" +{}={}", o, LoadParam(base, screen + o));
      REXLOG_INFO("[targets] the screen object {:08X}:{}", screen, words);
    }
  }
  if (!list)
    return;
  const uint32_t b = LoadParam(base, list), e = LoadParam(base, list + 4);
  for (uint32_t at = b; at && at < e && at - b < 8 * 64; at += 8) {
    const uint32_t obj = LoadParam(base, at);
    const uint8_t used = base[at + 4];
    if (!obj)
      continue;
    REXLOG_INFO("[targets]   {:08X} {}x{} format {} flags {:08X}{}", obj, LoadParam(base, obj + 16),
                LoadParam(base, obj + 20), LoadParam(base, obj + 32), LoadParam(base, obj + 8), used ? " (used)" : "");
  }
}

extern "C" REX_FUNC(sub_82892A78) {
  static std::atomic<int8_t> on_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool on = rex::OnceFlag(on_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_diag_targets)); });
  const uint32_t r4 = ctx.r4.u32, w = ctx.r5.u32, h = ctx.r6.u32, r7 = ctx.r7.u32, r8 = ctx.r8.u32, r9 = ctx.r9.u32,
                 r10 = ctx.r10.u32, out = ctx.r3.u32;
  const uint32_t lr = uint32_t(ctx.lr);
  __imp__sub_82892A78(ctx, base);
  if (!on)
    return;
  const uint32_t obj = out ? LoadParam(base, out) : 0;
  uint32_t count = 0, subs = 0;
  if (obj) {
    subs = LoadParam(base, obj + 36);
    count = LoadParam(base, obj + 40);
  }
  REXLOG_INFO("[targets] made {}x{} (r4 {} r7 {} r8 {:X} r9 {:X} r10 {:X}, from {:08X}): object {:08X}, {} parts", w, h,
              r4, r7, r8, r9, r10, lr, obj, count);
  for (uint32_t i = 0; subs && i < count && i < 16; ++i) {
    const uint32_t sub = subs + i * 144;
    REXLOG_INFO("[targets]   part {}: {:08X} {}x{} format {} flags {:08X}", i, sub, LoadParam(base, sub + 16),
                LoadParam(base, sub + 20), LoadParam(base, sub + 32), LoadParam(base, sub + 8));
  }
}
