// fnxf_xiii_2 (2026-12-27): the state calls the engine's drawing layer makes for every draw, as native code. The hooks:
// fnxf_xiii_2_native_draw_state.cpp.
//
// The layer (82C3xxxx) sets a draw's state through one object, whose functions put the values in the engine's own tables and hand
// them to Direct3D's setters one value at a time. Nothing on the way looks at whether a value changed. Here each of the
// engine's calls is one function that writes what the whole chain under it writes:
//   VertexStreams  sub_8251B768: all 16 vertex streams (8284BF60 each) and the vertex declaration (82849298)
//   SamplerFilter  sub_8295FCD0 (+112 of the object), sub_825189D0 its second half: filters, the LOD bias, the anisotropy
//                  (8284B5E8, 8284B440, 8284B9A8)
//   SamplerAddress sub_8295EEF8 (+88), sub_82518910 its second half: the three address modes
//   BlendOps       sub_8295F3E0 (+32: 82849CC8, 82849E78), BlendFactors sub_82251478 (82849D58, 82849DE8, 82849EE8, 82849F58)
// The same words with the same values, each word once (its last value), the same store cards and the same dirty bits. Left
// out: the stack the replaced functions wrote below the caller's frame, and the volatile registers at the return (no caller
// reads them: _claude/draw_state_1227/vt.py). The test (_claude/draw_state_1227/test): the generated functions against these
// on random memory, all of the guest memory compared.
//
// Guest addresses are written 0x8251'B768u: tools/direct_calls.py takes any 8-digit 82/83 number in app/src's code for a
// hooked function's name.
#pragma once

#include <bit>
#include <cstdint>

#include "fnxf_xiii_2_native_device.h"

REX_EXTERN(__imp__sub_82853030);  // the next segment of the device's list of references (the list is full: rare)

namespace fnxf_xiii_2::native_draw_state {

REX_DEVICE_STORES();  // rex/ppc/split.h: what goes to the device marks its lines for the draws' capture

// A store of what is there already is left out (2026-12-30): it changes neither window (rex/ppc/split.h), and without it the page is not copied for the
// next split nor the device's line taken for the draw. Most of what the engine sets for a draw is what the draw before had.
inline void Set32(uint8_t *base, uint32_t ea, uint32_t value) {
  if (REX_LOAD_U32(ea) != value)
    REX_STORE_U32_C(ea, value);
}
inline void Set8(uint8_t *base, uint32_t ea, uint8_t value) {
  if (REX_LOAD_U8(ea) != value)
    REX_STORE_U8_C(ea, value);
}

constexpr uint32_t kDevice = 0x82E9'A420u;         // the pointer to the D3DDevice
constexpr uint32_t kVertexBuffers = 0x82E9'A42Cu;  // the index of the frame's copy of a dynamic vertex buffer
constexpr uint32_t kStreams = 0x82E9'A6B0u;        // 16 bytes a stream: +12 the buffer, +16 the offset, +20 the stride
constexpr uint32_t kSamplers = 0x82E9'A9D0u;       // the engine's own record of the samplers, 48 bytes each
constexpr uint32_t kBlend = 0x82E9'A7D0u;          // and of the blend state
constexpr uint32_t kFilterTable = 0x8206'8F40u;    // the engine's values as Direct3D's (read-only)
constexpr uint32_t kAddressTable = 0x8206'8EF8u;
constexpr uint32_t kBlendOpTable = 0x8218'24B4u;
constexpr uint32_t kBlendTable = 0x8200'1130u;
constexpr uint32_t kAnisotropyTable = 0x8214'69A0u;

// The state's words (fnxf_xiii_2_native_device.h), by the D3DDevice's offsets.
struct States {
  uint8_t *const state;
  States(uint8_t *base, uint32_t device) : state(native_device::State(base + device, device)) {}
  uint32_t Get32(uint32_t offset) const {
    uint32_t v;
    __builtin_memcpy(&v, state + offset, 4);
    return __builtin_bswap32(v);
  }
  uint32_t Get8(uint32_t offset) const { return state[offset]; }
  void Put32(uint32_t offset, uint32_t value) const {
    if (Get32(offset) == value) return;
    value = __builtin_bswap32(value);
    __builtin_memcpy(state + offset, &value, 4);
    native_device::Changed(state + offset);
  }
  void Put8(uint32_t offset, uint8_t value) const {
    if (state[offset] == value) return;
    state[offset] = value;
    native_device::Changed(state + offset);
  }
};
constexpr uint32_t kFetch = 1152, kBlendState = 12280, kBlendControl = 12284;

inline uint32_t Rotl(uint32_t v, unsigned n) { return std::rotl(v, int(n)); }
inline uint32_t Insert(uint32_t into, uint32_t v, unsigned n, uint32_t mask) { return (into & ~mask) | (Rotl(v, n) & mask); }
inline uint64_t FetchBit(uint32_t n) { return n < 64 ? (uint64_t(1) << 63) >> n : 0; }

// What Direct3D does with a resource it held before another takes its place: its fence, or its place in the device's list.
inline void Unbind(PPCContext &ctx, uint8_t *base, uint32_t device, uint32_t old) {
  if (const uint32_t fence = REX_LOAD_U32(device + 11036)) {
    Set32(base, old + 8, fence);
    return;
  }
  if (!(REX_LOAD_U32(device + 11040) & REX_LOAD_U32(old)))
    return;
  uint32_t at = REX_LOAD_U32(device + 13928);
  if (at >= REX_LOAD_U32(device + 13932)) [[unlikely]] {
    // Below the frames of the two replaced functions, as they would have called it.
    const uint32_t r1 = ctx.r1.u32;
    ctx.r1.u32 = r1 - 288;
    ctx.r3.u64 = device;
    __imp__sub_82853030(ctx, base);
    ctx.r1.u32 = r1;
    at = ctx.r3.u32;
  }
  // rlwimi r11,old,30,2,31 over the stack's word, then its bit 30 cleared (rlwinm 0,2,0): the word's top bit is what the
  // stack held. The generated code reads it uninitialised; the frame's word is read here too.
  const uint32_t word = ((old >> 2) | (REX_LOAD_U32(ctx.r1.u32 - 288 + 80) & 0xC0000000u)) & 0xBFFFFFFFu;
  REX_STORE_U64_C(at, (uint64_t(word) << 32) | 0xFFFFFFFFu);
  Set32(base, device + 13928, at + 8);
}

// sub_8251B768: r3 the declaration's object, or 0 (then there is none).
inline void VertexStreams(PPCContext &ctx, uint8_t *base) {
  const uint32_t declaration = ctx.r3.u32;
  const uint32_t device = REX_LOAD_U32(kDevice);
  const States states(base, device);
  const uint32_t copy = REX_LOAD_U32(kVertexBuffers) << 5;
  for (uint32_t i = 0; i < 16; ++i) {
    const uint32_t s = kStreams + i * 16;
    const uint32_t object = REX_LOAD_U32(s + 12);
    const uint32_t offset = REX_LOAD_U32(s + 16);
    const uint32_t stride = REX_LOAD_U32(s + 20);
    const uint32_t buffer = object ? object + copy + 40 : 0;
    if (buffer) {
      const uint32_t address = REX_LOAD_U32(buffer + 24) + offset;
      const uint32_t fetch = kFetch + (95 - i) * 8;  // vertex fetch constant 95 - i
      states.Put32(fetch, (((address >> 20) + 512) & 0x1000u) + (address & 0x1FFFFFFFu));
      states.Put32(fetch + 4, REX_LOAD_U32(buffer + 28) - offset);
    }
    const uint32_t slot = (i + 3209) * 4;
    if (const uint32_t old = states.Get32(slot))
      Unbind(ctx, base, device, old);
    states.Put32(slot, buffer);
    states.Put8(i + 12904, uint8_t(stride >> 2));
  }
  states.Put32(12240, declaration ? REX_LOAD_U32(declaration + 4) : 0);
}

// 8284B5E8 and 8284B440: a sampler's magnification and minification filter and what follows from them in the fetch
// constant's words +12 (the filters, the anisotropy) and +16 (the border and the mips).
struct FilterWords {
  uint32_t w12, w16;
};
template <unsigned kFlagShift, uint32_t kFlagMask, unsigned kOldShift, unsigned kTableShift, uint32_t kTableMask, unsigned kPlace,
          uint32_t kPlaceMask>
inline FilterWords Filter(FilterWords w, uint32_t value, uint32_t anisotropy, uint32_t mips) {
  const uint32_t high = value >> 2;
  const uint32_t old = Rotl(w.w16, kOldShift) & 1u;
  const uint32_t flags = Insert(w.w16, high, kFlagShift, kFlagMask);
  uint32_t v = anisotropy & ~((old | high) - 1u);
  v = (Rotl(v, kTableShift) & kTableMask) | high | value;
  uint32_t w12 = Insert(w.w12, v, kPlace, kPlaceMask);
  w12 = Insert(w12, v, kPlace, 0x0E000000u);
  const uint32_t r = Rotl(w12, 31);
  const uint32_t mixed = (w12 & 0x80080000u) | (r & 0x7FF7FFFFu);
  const uint32_t two = (mips >> 2) - 1u;
  const uint32_t low = (Rotl(mixed, 13) & 0xFFFu & two) + (mips & ~two);
  return {w12, (flags & 0xFFFFFFFCu) | (low & 3u)};
}

// sub_825189D0: r3 the sampler, r4 / r5 / r6 the engine's magnification, minification and mip filter, r7 the LOD bias in
// eighths (its low byte, signed).
inline void SamplerFilterDevice(uint8_t *base, uint32_t sampler, uint32_t mag, uint32_t min, uint32_t mip, uint32_t bias) {
  const States states(base, REX_LOAD_U32(kDevice));
  const uint32_t fetch = kFetch + sampler * 24;
  const uint32_t anisotropy = REX_LOAD_U32(kAnisotropyTable + uint32_t(states.Get8(sampler + 10864)) * 4);
  const uint32_t mips = states.Get8(sampler + 10890);
  const bool own = REX_LOAD_U8(kSamplers + 28 + sampler * 48) == 1;
  const uint32_t mag_value = own ? REX_LOAD_U32(kFilterTable - 52 + mag * 4) : 4u;
  const uint32_t min_value = own ? REX_LOAD_U32(kFilterTable - 52 + min * 4) : 4u;
  const uint32_t mip_value = own ? REX_LOAD_U32(kFilterTable - 52 + mip * 4) : 1u;
  FilterWords w{states.Get32(fetch + 12), states.Get32(fetch + 16)};
  w = Filter<10, 0x400u, 21, 6, 0xFFFFFFC0u, 19, 0x00180000u>(w, mag_value, anisotropy, mips);
  w = Filter<11, 0x800u, 22, 4, 0xFFFFFFF0u, 21, 0x00600000u>(w, min_value, anisotropy, mips);
  w.w12 = Insert(w.w12, mip_value, 23, 0x01800000u);
  states.Put32(fetch + 12, w.w12);
  // 8284B9A8: the bias in 32nds; an eighth is exact in a float, so the conversions are the integer 4 * bias.
  w.w16 = Insert(w.w16, uint32_t(int32_t(int8_t(bias)) * 4), 12, 0x003FF000u);
  states.Put32(fetch + 16, w.w16);
  const uint32_t aniso = REX_LOAD_U32(kFilterTable + REX_LOAD_U32(kBlend + 292) * 4);
  states.Put32(fetch + 20, Insert(states.Get32(fetch + 20), aniso, 3, 0x18u));
}

// sub_8295FCD0: r4 the sampler, r5 / r6 / r7 the filters, f1 the LOD bias.
inline void SamplerFilter(PPCContext &ctx, uint8_t *base) {
  const uint32_t sampler = ctx.r4.u32, mag = ctx.r5.u32, min = ctx.r6.u32, mip = ctx.r7.u32;
  const float scaled = float(ctx.f1.f64 * 8.0);
  // fctiwz's low byte: towards zero; what an int32 cannot hold saturates (0x7FFFFFFF / 0x80000000), as does a NaN.
  const int32_t whole = scaled >= 2147483648.0f ? INT32_MAX : scaled > -2147483904.0f ? int32_t(scaled) : INT32_MIN;
  const uint32_t bias = uint32_t(whole) & 0xFFu;
  const uint32_t record = kSamplers + sampler * 48;
  Set32(base, record + 36, mag);
  Set32(base, record + 32, min);
  Set32(base, record + 40, mip);
  Set8(base, record + 44, uint8_t(bias));
  SamplerFilterDevice(base, sampler, mag, min, mip, bias);
}

// sub_82518910: r3 the sampler, r4 / r5 / r6 its address modes.
inline void SamplerAddressDevice(uint8_t *base, uint32_t sampler, uint32_t u, uint32_t v, uint32_t w) {
  const States states(base, REX_LOAD_U32(kDevice));
  const uint32_t fetch = kFetch + sampler * 24;
  uint32_t word = states.Get32(fetch);
  word = Insert(word, REX_LOAD_U32(kAddressTable + u * 4), 10, 0x1C00u);
  word = Insert(word, REX_LOAD_U32(kAddressTable + v * 4), 13, 0xE000u);
  word = Insert(word, REX_LOAD_U32(kAddressTable + w * 4), 16, 0x70000u);
  states.Put32(fetch, word);
}

// sub_8295EEF8: r4 the sampler, r5 / r6 / r7 the address modes, r8 the border colour (kept, not handed on).
inline void SamplerAddress(PPCContext &ctx, uint8_t *base) {
  const uint32_t sampler = ctx.r4.u32, u = ctx.r5.u32, v = ctx.r6.u32, w = ctx.r7.u32;
  const uint32_t record = kSamplers + sampler * 48;
  Set32(base, record + 4, u);
  Set32(base, record + 8, v);
  Set32(base, record + 12, w);
  Set32(base, record + 16, ctx.r8.u32);
  SamplerAddressDevice(base, sampler, u, v, w);
}

// The blend state's word for the four targets. Without separate alpha blending the alpha half is the colour's.
inline void StoreBlend(const States &states, uint32_t state) {
  states.Put32(kBlendState, state);
  const uint32_t control = states.Get32(kBlendControl);
  if (!(control & 0x80000000u))
    return;
  if (!(control & 0x40000000u)) {
    const uint32_t alpha = Rotl((state & 0x1010u) | (Rotl(state, 4) & 0x000FFFF0u), 12) & 0xFFFF0000u & ~0x00100000u & ~0x10000000u;
    state = alpha | (state & 0xFFFFu);
  }
  states.Put32(10552, state);
  states.Put32(10584, state);
  states.Put32(10588, state);
  states.Put32(10592, state);
}

// sub_8295F3E0: r4 the operation, the colour's and the alpha's.
inline void BlendOps(PPCContext &ctx, uint8_t *base) {
  const uint32_t op = ctx.r4.u32;
  Set32(base, kBlend + 20, op);
  Set32(base, kBlend + 32, op);
  const uint32_t value = REX_LOAD_U32(kBlendOpTable + op * 4);
  const States states(base, REX_LOAD_U32(kDevice));
  uint32_t state = states.Get32(kBlendState);
  state = Insert(state, value, 5, 0xE0u);
  state = Insert(state, value, 21, 0x00E00000u);
  StoreBlend(states, state);
}

// sub_82251478: r3 / r4 the colour's source and destination factor, r5 / r6 the alpha's.
inline void BlendFactors(PPCContext &ctx, uint8_t *base) {
  const uint32_t source = ctx.r3.u32, destination = ctx.r4.u32, source_alpha = ctx.r5.u32, destination_alpha = ctx.r6.u32;
  Set32(base, kBlend + 24, source);
  Set32(base, kBlend + 28, destination);
  Set32(base, kBlend + 36, source_alpha);
  Set32(base, kBlend + 40, destination_alpha);
  const States states(base, REX_LOAD_U32(kDevice));
  uint32_t state = states.Get32(kBlendState);
  state = Insert(state, REX_LOAD_U32(kBlendTable + source * 4), 0, 0x1Fu);
  state = Insert(state, REX_LOAD_U32(kBlendTable + destination * 4), 8, 0x1F00u);
  state = Insert(state, REX_LOAD_U32(kBlendTable + source_alpha * 4), 16, 0x001F0000u);
  state = Insert(state, REX_LOAD_U32(kBlendTable + destination_alpha * 4), 24, 0x1F000000u);
  StoreBlend(states, state);
}

}  // namespace fnxf_xiii_2::native_draw_state
