// fnxf_xiii_2 (2026-11-18): the hook that puts the native "set all 16 texture stages" (fnxf_xiii_2_native_apply_textures.h) in
// the place of sub_8251B768. In the build since 2026-11-18 (it was written first without being linked).
// Proof: tools/native_apply_textures_test (under qemu-aarch64, whole context and memory compared).
#include "fnxf_xiii_2_native_apply_textures.h"
#include <atomic>
#include <rex/once.h>  // fnxf_xiii_2 (2026-12-28, from mf2_nx)

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_native_apply_textures, true, "fnxf_xiii_2",
                    "The game's 'set all 16 texture stages' (sub_8251B768, every material apply) as native code. The "
                    "same calls and the same registers as the recompiled function")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(fnxf_xiii_2_apply_textures_changed, true, "fnxf_xiii_2",
                    "With fnxf_xiii_2_native_apply_textures: a stage whose SetTexture call would store only what is "
                    "already there is done without the call (only the stores that change a value). Same memory, same "
                    "registers after the apply; fewer store cards")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(fnxf_xiii_2_apply_textures_leave_clean, false, "fnxf_xiii_2",
                    "With fnxf_xiii_2_apply_textures_changed: a stage whose two fetch-constant words are unchanged does "
                    "not get its dirty bit set again. NOT the same memory as the game's code: a test switch")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DECLARE(bool, log_diagnostics);  // sdk/src/system/xobject.cpp

REX_EXTERN(__imp__sub_8251B768);
REX_EXTERN(sub_8284BF60);         // D3DDevice_SetTexture by its hookable name, as the recompiled code calls it
REX_EXTERN(__imp__sub_82849298);  // the recompiled code holds an inlined copy of this leaf: the same code

extern "C" REX_FUNC(sub_8251B768) {
  static std::atomic<int8_t> on_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool on = rex::OnceFlag(on_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_native_apply_textures)); });
  if (!on) {
    __imp__sub_8251B768(ctx, base);
    return;
  }
  static std::atomic<int8_t> changed_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool changed = rex::OnceFlag(changed_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_apply_textures_changed)); });
  if (!changed) {
    fnxf_xiii_2::native_apply_textures::Apply(ctx, base, sub_8284BF60, __imp__sub_82849298);
    return;
  }
  static std::atomic<int8_t> leave_clean_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool leave_clean = rex::OnceFlag(leave_clean_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_apply_textures_leave_clean)); });
  static std::atomic<int8_t> log_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool log = rex::OnceFlag(log_once_, [&] { return bool(REXCVAR_GET(log_diagnostics)); });
  // The game applies materials on one thread; were it ever two, these counts would be off, nothing else.
  static fnxf_xiii_2::native_apply_textures::Stats stats;
  fnxf_xiii_2::native_apply_textures::ApplyChanged(ctx, base, sub_8284BF60, __imp__sub_82849298, leave_clean, stats);
  if (log && stats.stages >= 2000000) [[unlikely]] {
    REXLOG_INFO("[applytex] {} stages: {} without SetTexture ({} of them without a store, {} with the dirty bit only)",
                stats.stages, stats.quick, stats.untouched, stats.mask_only);
    stats = {};
  }
}
