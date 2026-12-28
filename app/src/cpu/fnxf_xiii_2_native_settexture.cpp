// Proof: tools/native_settexture_test (400,000 trials under qemu-aarch64, whole context and memory: 0 differences).
// fnxf_xiii_2 (2026-11-18): the hook that puts the native D3DDevice_SetTexture (fnxf_xiii_2_native_settexture.h) in the place
// of sub_8284BF60. In the build since 2026-11-18 (it was written first without being linked).
#include "fnxf_xiii_2_native_settexture.h"
#include <atomic>
#include <rex/once.h>  // fnxf_xiii_2 (2026-12-28, from mf2_nx)

#include <rex/cvar.h>
#include <rex/hook.h>

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_native_settexture, true, "fnxf_xiii_2",
                    "D3DDevice_SetTexture (sub_8284BF60, 10,113 calls a frame in New Bodhum) as native code. The same "
                    "stores and the same registers as the recompiled function")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

REX_EXTERN(__imp__sub_8284BF60);
REX_EXTERN(__imp__sub_82853030);  // the command ring's make-room function, as the recompiled code calls it

extern "C" REX_FUNC(sub_8284BF60) {
  static std::atomic<int8_t> on_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool on = rex::OnceFlag(on_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_native_settexture)); });
  if (!on) {
    __imp__sub_8284BF60(ctx, base);
    return;
  }
  fnxf_xiii_2::native_settexture::SetTexture(ctx, base, __imp__sub_82853030);
}
