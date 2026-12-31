// fnxf_xiii_2 (2026-12-27): the engine's state calls for every draw as native code: fnxf_xiii_2_native_draw_state.h (vertex
// streams, samplers, blending) and fnxf_xiii_2_native_draw_params.h (a material's shader parameters), _textures.h (a texture and its
// sampler), _material.h (the states of a material), which say what they do and how they were checked. The Ark (the main thread is the limit there): the effects' 422 draws a frame
// cost 19 us each on the main thread, these calls about 3 us of it (NOTES.md, 2026-12-27).
//
// fnxf_xiii_2_native_draw_state off: the generated functions, as before (to measure one against the other).
#include "fnxf_xiii_2_pch.h"

#include <rex/cvar.h>
#include <rex/hook.h>

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_native_draw_state, true, "fnxf_xiii_2",
                    "The engine's per-draw calls for vertex streams, samplers, blending and shader parameters as native code instead of the "
                    "recompiled chain down to Direct3D's setters")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

#include "fnxf_xiii_2_native_draw_material.h"
#include "fnxf_xiii_2_native_draw_params.h"
#include "fnxf_xiii_2_native_draw_state.h"
#include "fnxf_xiii_2_native_draw_textures.h"
#include "fnxf_xiii_2_once.h"

REX_EXTERN(__imp__sub_8251B768);
REX_EXTERN(__imp__sub_8295FCD0);
REX_EXTERN(__imp__sub_825189D0);
REX_EXTERN(__imp__sub_8295EEF8);
REX_EXTERN(__imp__sub_82518910);
REX_EXTERN(__imp__sub_8295F3E0);
REX_EXTERN(__imp__sub_82251478);
REX_EXTERN(__imp__sub_82BED5F0);
REX_EXTERN(__imp__sub_82BEE1B8);
REX_EXTERN(__imp__sub_82BED370);  // the rest of sub_82BEE1B8: the lights, the shadows, the scene's own parameters
REX_EXTERN(__imp__sub_82BEDE18);

namespace {
namespace nds = fnxf_xiii_2::native_draw_state;
namespace ndp = fnxf_xiii_2::native_draw_params;

bool On() {
  static std::atomic<int8_t> on{-1};
  return fnxf_xiii_2::OnceFlag(on, [] { return REXCVAR_GET(fnxf_xiii_2_native_draw_state); });
}
}  // namespace

extern "C" REX_FUNC(sub_8251B768) {
  if (On())
    nds::VertexStreams(ctx, base);
  else
    __imp__sub_8251B768(ctx, base);
}
extern "C" REX_FUNC(sub_8295FCD0) {
  if (On())
    nds::SamplerFilter(ctx, base);
  else
    __imp__sub_8295FCD0(ctx, base);
}
extern "C" REX_FUNC(sub_825189D0) {
  if (On())
    nds::SamplerFilterDevice(base, ctx.r3.u32, ctx.r4.u32, ctx.r5.u32, ctx.r6.u32, ctx.r7.u32);
  else
    __imp__sub_825189D0(ctx, base);
}
extern "C" REX_FUNC(sub_8295EEF8) {
  if (On())
    nds::SamplerAddress(ctx, base);
  else
    __imp__sub_8295EEF8(ctx, base);
}
extern "C" REX_FUNC(sub_82518910) {
  if (On())
    nds::SamplerAddressDevice(base, ctx.r3.u32, ctx.r4.u32, ctx.r5.u32, ctx.r6.u32);
  else
    __imp__sub_82518910(ctx, base);
}
extern "C" REX_FUNC(sub_8295F3E0) {
  if (On())
    nds::BlendOps(ctx, base);
  else
    __imp__sub_8295F3E0(ctx, base);
}
extern "C" REX_FUNC(sub_82251478) {
  if (On())
    nds::BlendFactors(ctx, base);
  else
    __imp__sub_82251478(ctx, base);
}
extern "C" REX_FUNC(sub_82BED5F0) {
  if (On() && ndp::OwnClasses(base))
    ndp::PixelParameter(ctx, base);
  else
    __imp__sub_82BED5F0(ctx, base);
}
extern "C" REX_FUNC(sub_82BEE1B8) {
  if (!On() || !ndp::OwnClasses(base)) {
    __imp__sub_82BEE1B8(ctx, base);
    return;
  }
  const uint32_t material = ctx.r3.u32;
  const uint64_t r4 = ctx.r4.u64;
  ndp::MaterialConstants(base, material);
  for (PPCFunc *rest : {__imp__sub_82BED370, __imp__sub_82BEDE18}) {
    ctx.r3.u64 = material;
    ctx.r4.u64 = r4;
    rest(ctx, base);
  }
}
REX_EXTERN(__imp__sub_82848AD0);
// D3DDevice_SetVertexShaderConstantF (r3 the device, r4 the first register, r5 the values, r6 how many, r7 the groups' dirty bits).
extern "C" REX_FUNC(sub_82848AD0) {
  if (!On()) {
    __imp__sub_82848AD0(ctx, base);
    return;
  }
  REX_SPLIT_JOIN();
  REX_DEVICE_STORES();
  const uint32_t device = ctx.r3.u32, reg = ctx.r4.u32, count = ctx.r6.u32;
  if (device == rex::split::g_device_area && REX_LOAD_U32(device + 0x2B1C) && reg < 256 && count <= 256 - reg &&
      ctx.r7.u64 == fnxf_xiii_2::native_device::GroupsOf(reg, count)) [[likely]] {  // only the groups that became another are marked
    fnxf_xiii_2::native_device::Record r(base + device, fnxf_xiii_2::native_device::State(base + device, device));
    r.constant_marks[0] |= fnxf_xiii_2::native_device::WriteConstants(r.state, false, reg, base + ctx.r5.u32, count);
    return;
  }
  const rex::split::DeviceFunction device_function(ctx.r13.u32);
  const uint32_t to = (((reg + 120) << 4) + device) & ~15u, bytes = count * 16;
  if (bytes) {
    std::memmove(base + to, base + ctx.r5.u32, bytes);
    REX_CARD(to);
    REX_CARD(to + bytes - 1);
  }
  REX_STORE_U64_C(device, REX_LOAD_U64(device) | ctx.r7.u64);
}
REX_EXTERN(__imp__sub_82BFBAA0);
REX_EXTERN(__imp__sub_82BF14C8);
extern "C" REX_FUNC(sub_82BFBAA0) {
  if (!On() || !fnxf_xiii_2::native_draw_textures::OwnClasses(base) ||
      !fnxf_xiii_2::native_draw_textures::TextureBinding(ctx, base))
    __imp__sub_82BFBAA0(ctx, base);
}
extern "C" REX_FUNC(sub_82BF14C8) {
  if (On() && fnxf_xiii_2::native_draw_textures::OwnClasses(base))
    fnxf_xiii_2::native_draw_material::Material(ctx, base);
  else
    __imp__sub_82BF14C8(ctx, base);
}
