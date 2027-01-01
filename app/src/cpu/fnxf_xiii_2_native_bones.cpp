// fnxf_xiii_2 (2026-12-31, from fnxf_xiii_lr): sub_828AA158, a bone's transform (its rotation through its parent's, the matrix of that rotation with scale
// and translation, that matrix through the bone's own), with the functions it calls, as one native function: fnxf_xiii_2_native_bones.h, made from the
// generated code by _claude/bones/make_bones.py. The native runs the generated functions' own statements: the guest registers in C++ locals, the callees
// inlined, the guest stack frames of the whole call in a local array.
//
// fnxf_xiii_2_native_bones off: the generated function, as before. Also when the guest r1 is not 16-byte aligned (the frame's offsets assume it; the
// game's stacks always are). AArch64 (the Switch) only.
#include "fnxf_xiii_2_pch.h"

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>

#include <atomic>
#include <cstring>

REXCVAR_DECLARE(bool, log_diagnostics);  // sdk/src/system/xobject.cpp

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_native_bones, true, "fnxf_xiii_2",
                    "The bones' transform (the job workers' hottest function, with the functions it calls) as one "
                    "native function instead of the recompiled ones")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

#if defined(__aarch64__)

REX_EXTERN(__imp__sub_828AA158);

// fnxf_xiii_2 (2026-12-31): the header (made from the generated code after the passes) uses tools/vec_unaligned_loads.py's
// REX_LOAD_SPLAT, which the pch defines only while that pass is on (RENUT_VEC_UNALIGNED=0 leaves it out): then the
// pass's own definition here (rex/ppc/vec_unaligned_loads.h).
#ifndef REX_LOAD_SPLAT
#include <rex/ppc/vec_unaligned_loads.h>
#define REX_LOAD_SPLAT(ea) rex::ppc::LoadWordSplat(base, (u32)(ea))
#endif
#include "fnxf_xiii_2_native_bones.h"

namespace {
std::atomic<bool> g_logged{false};
}  // namespace

extern "C" REX_FUNC(sub_828AA158) {
  if (!REXCVAR_GET(fnxf_xiii_2_native_bones) || (ctx.r1.u32 & 0xF) != 0) {
    __imp__sub_828AA158(ctx, base);
    return;
  }
  if (!g_logged.load(std::memory_order_relaxed) && !g_logged.exchange(true))
    if (REXCVAR_GET(log_diagnostics)) REXLOG_INFO("[bones] native: the bones' transform (fnxf_xiii_2_native_bones)");
  fnxf_xiii_2::native_bones::Transform(ctx, base);
}

#endif  // __aarch64__
