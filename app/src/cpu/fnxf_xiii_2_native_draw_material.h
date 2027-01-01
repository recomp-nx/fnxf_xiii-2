// fnxf_xiii_2 (2026-12-27): a material set for a draw, sub_82BF14C8, as native code (the fourth part of the draws' state
// calls: fnxf_xiii_2_native_draw_state.h). The hook: fnxf_xiii_2_native_draw_state.cpp.
//
// The function sets the transforms and parameters (sub_82BEE518) and the textures (sub_82BF0E70), then hands some fifteen
// states one by one to small functions, each of which looks whether the engine's record (kState) has the value and calls the
// device object only when not. Nearly all have it. Here the looks are made in place, and a state that changes goes straight
// into the record of the state (fnxf_xiii_2_native_draw_states.h).
#pragma once

#include <bit>
#include <cstdint>

#include "fnxf_xiii_2_native_draw_states.h"
#include "fnxf_xiii_2_native_draw_transforms.h"

REX_EXTERN(sub_82BEE518);
REX_EXTERN(sub_82BF0E70);

namespace fnxf_xiii_2::native_draw_material {

REX_DEVICE_STORES();  // rex/ppc/split.h: what goes to the device marks its lines for the draws' capture

constexpr uint32_t kDrawFlags = 0x82EB'D778u;                            // bit 6: no depth test for this effect
constexpr uint32_t kFlagsAnd = 0x82CD'2730u, kFlagsOr = 0x82CD'2734u;  // a debug menu's masks over a material's flags

// sub_82BF14C8: r3 the material, r4 / r5 the mesh's and the draw's parameters.
inline void Material(PPCContext &ctx, uint8_t *base) {
  const uint32_t m = ctx.r3.u32;
  const uint32_t r1 = ctx.r1.u32;
  ctx.r1.u32 = r1 - 144;  // the frame: the called functions write below it
  ctx.r6.u64 = ctx.r5.u64;
  ctx.r5.u64 = m;
  ctx.r3.u64 = REX_LOAD_U32(m + 4);
  if (!native_draw_transforms::Transforms(ctx, base)) [[unlikely]]
    sub_82BEE518(ctx, base);
  ctx.r3.u64 = m;
  sub_82BF0E70(ctx, base);

  native_draw_states::Set(base, m, REX_LOAD_U32(kDrawFlags));
  const uint32_t flags = (REX_LOAD_U32(m + 16) & REX_LOAD_U32(kFlagsAnd)) | REX_LOAD_U32(kFlagsOr);
  if (REX_LOAD_U32(m + 16) != flags)
    REX_STORE_U32_C(m + 16, flags);
  ctx.r1.u32 = r1;
}

}  // namespace fnxf_xiii_2::native_draw_material
