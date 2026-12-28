// fnxf_xiii_2 (2026-11-18): the hook that puts the native sampler-state apply (fnxf_xiii_2_native_sampler_apply.h) in the place
// of sub_825189D0. In the build since 2026-11-18 (it was written first without being linked).
// Proof: tools/native_sampler_apply_test (under qemu-aarch64, whole context and memory compared).
#include "fnxf_xiii_2_native_sampler_apply.h"
#include <atomic>
#include <rex/once.h>  // fnxf_xiii_2 (2026-12-28, from mf2_nx)

#include <rex/cvar.h>
#include <rex/hook.h>

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_native_sampler_apply, true, "fnxf_xiii_2",
                    "The game's sampler-state apply (sub_825189D0, 1,566 calls a frame in New Bodhum) as native code. "
                    "The same stores and the same registers as the recompiled function")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

REX_EXTERN(__imp__sub_825189D0);
REX_EXTERN(__imp__sub_8284B5E8);
REX_EXTERN(__imp__sub_8284B440);
REX_EXTERN(sub_8284B9A8);  // the hookable name, as the recompiled code calls it

extern "C" REX_FUNC(sub_825189D0) {
  static std::atomic<int8_t> on_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool on = rex::OnceFlag(on_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_native_sampler_apply)); });
  if (!on) {
    __imp__sub_825189D0(ctx, base);
    return;
  }
  fnxf_xiii_2::native_sampler_apply::Apply(ctx, base, __imp__sub_8284B5E8, __imp__sub_8284B440, sub_8284B9A8);
}
