// fnxf_xiii_2 (2026-12-27): a material's texture put on a sampler as native code: sub_82BFBAA0, one entry of the list that
// sub_82BED088 walks for every draw (the third part of the draws' state calls: fnxf_xiii_2_native_draw_state.h). The hook:
// fnxf_xiii_2_native_draw_state.cpp.
//
// The entry (r3): +0 a texture, +8 it is its own (else one of the draw's list, r4: +12, +40 how many), +9 the row of the
// sampler table (-1: the defaults) and the list's index, +10 the sampler (128 on: a vertex shader's: the generated code).
// The engine keeps what it set last (kState: +16 the textures, +112 / +128 / +144 / +160 the address modes and the border)
// and calls its device object only for another value; the filters and the anisotropy it sets every time. The same here, with
// the object's functions in place (8295EEA0 -> 8284F548 called, 8295EEF8, 8295FCD0, 8295FC10).
// The test: _claude/draw_state_1227/test3.
#pragma once

#include "fnxf_xiii_2_native_draw_state.h"

REX_EXTERN(sub_8284F548);  // D3DDevice_SetTexture

namespace fnxf_xiii_2::native_draw_textures {

REX_DEVICE_STORES();  // rex/ppc/split.h: what goes to the device marks its lines for the draws' capture

namespace nds = fnxf_xiii_2::native_draw_state;

constexpr uint32_t kDeviceObject = 0x82EA'7920u, kDeviceObjectClass = 0x8217'E1C0u;
constexpr uint32_t kTextureObject = 0x82EA'7940u, kTextureObjectClass = 0x8217'E464u;
constexpr uint32_t kState = 0x82EB'D580u;         // the engine's record of what is set
constexpr uint32_t kSamplerTable = 0x82EB'D658u;  // 12 bytes a row
constexpr uint32_t kNoTexture = 0x82E9'A424u;     // -> the texture set for none

inline bool OwnClasses(uint8_t *base) {
  return REX_LOAD_U32(REX_LOAD_U32(kDeviceObject)) == kDeviceObjectClass &&
         REX_LOAD_U32(REX_LOAD_U32(kTextureObject)) == kTextureObjectClass;
}

// sub_82BFBAA0. False: not one for here (nothing done).
inline bool TextureBinding(PPCContext &ctx, uint8_t *base) {
  const uint32_t entry = ctx.r3.u32, list = ctx.r4.u32;
  const uint32_t sampler = REX_LOAD_U8(entry + 10);
  if (sampler >= 16)
    return false;
  const int32_t row = int8_t(REX_LOAD_U8(entry + 9));
  // sub_82BFB850: the texture
  uint32_t texture = REX_LOAD_U32(entry);
  if (!REX_LOAD_U8(entry + 8) && row != -1) {
    const uint32_t textures = int32_t(REX_LOAD_U8(list + 40)) > row ? REX_LOAD_U32(list + 12) : 0;
    texture = textures ? REX_LOAD_U32(textures + uint32_t(row) * 4) : 0;
  }
  const uint32_t surface = texture ? REX_LOAD_U32(texture + 20) : 0;
  uint32_t mag = 2, min = 2, mip = 2, u = 0, v = 0, border = 7, anisotropy = 0;
  float bias = 0.0f;
  if (row != -1) {
    const uint32_t r = kSamplerTable + uint32_t(row) * 12;
    const uint32_t flags = REX_LOAD_U8(r + 7);
    u = REX_LOAD_U8(r + 4);
    v = REX_LOAD_U8(r + 5);
    mag = REX_LOAD_U8(r + 8);
    min = REX_LOAD_U8(r + 9);
    border = REX_LOAD_U8(r + 11);
    mip = 0;
    if (flags & 1) {
      bias = std::bit_cast<float>(REX_LOAD_U32(r));
      mip = REX_LOAD_U8(r + 10);
    }
    anisotropy = flags & 2 ? 0xFFFFFFFFu : 0;
  }
  if (surface && REX_LOAD_U32(surface + 32) == 9) {  // sub_82BFB4B0: a texture of kind 9 is not filtered nor repeated
    mag = min = mip = 1;
    u = v = 3;
  }
  // sub_82BEF780: the texture, when it is another
  if (REX_LOAD_U32(kState + 16 + sampler * 4) != surface) {
    nds::Set32(base, kState + 16 + sampler * 4, surface);
    nds::Set32(base, nds::kSamplers + sampler * 48, surface);
    ctx.r3.u64 = REX_LOAD_U32(nds::kDevice);
    ctx.r4.u64 = sampler;
    ctx.r5.u64 = REX_LOAD_U32((surface ? surface : REX_LOAD_U32(kNoTexture)) + 112);
    ctx.r6.u64 = nds::FetchBit(sampler + 32);
    sub_8284F548(ctx, base);
  }
  // sub_82BEFE00: the address modes (u, v, 0) and the border
  const uint32_t state = kState + sampler;
  if (REX_LOAD_U8(state + 112) != uint8_t(u) || REX_LOAD_U8(state + 128) != uint8_t(v) || REX_LOAD_U8(state + 144) != 0 ||
      REX_LOAD_U8(state + 160) != uint8_t(border)) {
    nds::Set8(base, state + 112, uint8_t(u));
    nds::Set8(base, state + 128, uint8_t(v));
    nds::Set8(base, state + 144, 0);
    nds::Set8(base, state + 160, uint8_t(border));
    ctx.r4.u64 = sampler;
    ctx.r5.u64 = uint64_t(int64_t(int8_t(u)));
    ctx.r6.u64 = v;
    ctx.r7.u64 = 0;
    ctx.r8.u64 = border;
    nds::SamplerAddress(ctx, base);
  }
  // the filters and the bias
  ctx.f1.f64 = double(bias);
  ctx.r4.u64 = sampler;
  ctx.r5.u64 = mag;
  ctx.r6.u64 = min;
  ctx.r7.u64 = mip;
  nds::SamplerFilter(ctx, base);
  // 8295FC10: the anisotropy's switch, as four bytes that are all of it or none
  const nds::States states(base, REX_LOAD_U32(nds::kDevice));
  const uint32_t word = 1172 + sampler * 24;
  nds::Set32(base, nds::kSamplers + 20 + sampler * 48, anisotropy);
  states.Put32(word, (states.Get32(word) & 0xFFFFFFFCu) | (anisotropy ? 1u : 0u));
  return true;
}

}  // namespace fnxf_xiii_2::native_draw_textures
