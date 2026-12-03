// fnxf_xiii_2 (2026-11-18): the game's sampler-state apply sub_825189D0 as native code. In the build since 2026-11-18
// (the hook is fnxf_xiii_2_native_sampler_apply.cpp).
//
// 1,566 calls a frame in New Bodhum on the main thread (0.60 % of that thread's own time).
//
// The function (read from the generated code, fnxf_xiii_2_recomp.103.cpp):
//   sub_825189D0(r3 = sampler, r4 = address mode U, r5 = address mode V, r6 = a filter index, r7 = a signed byte)
//   device = [0x82E9A420]
//   if (u8 [0x82E9A9EC + sampler * 48] == 1) {              // the stage's texture kind
//     sub_8284B5E8(device, sampler, table[r4])               // table: the words at 0x82068F0C
//     sub_8284B440(device, sampler, table[r5])
//     two bits (mask 0x01800000) of [device + sampler * 24 + 1164] = table[r6] << 23
//   } else {
//     sub_8284B5E8(device, sampler, 4);  sub_8284B440(device, sampler, 4)
//     the same two bits = 1 << 23
//   }
//   u64 [device + 24] |= bit                                 // bit = 0x8000000000000000 >> (sampler + 32)
//   sub_8284B9A8(device, sampler, the bits of float(int8(r7)) * 0.125)     // through a stack slot, as the game's code
//   two bits (mask 0x18) of [device + sampler * 24 + 1172] = words at 0x82068F40 [ [0x82E9A8F4] ] << 3
//   u64 [device + 24] |= bit
//
// Written statement for statement from the recompiled function: the same loads and stores in the same order (the
// back chain at r1-144 and the stack slot at r1-64 included, a store card for every store outside the stack) and the
// same values left in the volatile registers, lr, f11-f13 and the float mode. It does the same work as before; what
// a native version saves is only what the compiler can do with it. tools/native_sampler_apply_test compares the
// whole context and the memory after each call.
#pragma once

#include <bit>
#include <cstdint>
#include <cstring>

namespace fnxf_xiii_2::native_sampler_apply {

inline uint32_t Load32(const uint8_t *base, uint32_t ea) {
  uint32_t v;
  std::memcpy(&v, base + ea, 4);
  return __builtin_bswap32(v);
}
inline uint64_t Load64(const uint8_t *base, uint32_t ea) {
  uint64_t v;
  std::memcpy(&v, base + ea, 8);
  return __builtin_bswap64(v);
}
inline void StackStore32(uint8_t *base, uint32_t ea, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(base + ea, &v, 4);
}
inline void StackStore64(uint8_t *base, uint32_t ea, uint64_t v) {
  v = __builtin_bswap64(v);
  std::memcpy(base + ea, &v, 8);
}
inline void Store32(uint8_t *base, uint32_t ea, uint32_t v) {
  StackStore32(base, ea, v);
  base[ea >> 12] = 0;  // the store card
}
inline void Store64(uint8_t *base, uint32_t ea, uint64_t v) {
  StackStore64(base, ea, v);
  base[ea >> 12] = 0;
}

constexpr uint32_t kKinds = 0x82E9A9ECu;       // u8 [kKinds + sampler * 48]
constexpr uint32_t kDevicePointer = 0x82E9A420u;
constexpr uint32_t kTable = 0x82068F40u;       // words; the address / filter table is 52 bytes below it
constexpr uint32_t kSetting = 0x82E9A7D0u;     // [kSetting + 292]: an index into kTable

// 'set_u', 'set_v', 'set_bias': sub_8284B5E8, sub_8284B440 and sub_8284B9A8, called with ctx and base as the game's
// code calls them (r3 the device, r4 the sampler, r5 the value).
template <class Ctx, class SetU, class SetV, class SetBias>
void Apply(Ctx &ctx, uint8_t *base, SetU &&set_u, SetV &&set_v, SetBias &&set_bias) {
  ctx.lr = 0x825189D8;
  const uint32_t frame = ctx.r1.u32 - 144;
  StackStore32(base, frame, ctx.r1.u32);  // stwu r1,-144(r1)
  ctx.r1.u32 = frame;

  uint64_t r11 = uint32_t(ctx.r3.u32 << 1);
  ctx.r10.s64 = -2098593792;  // 0x82EA0000
  ctx.r9.u64 = ctx.r3.u64 + r11;
  const uint64_t r26 = ctx.r7.u64;
  ctx.r7.s64 = (ctx.r10.s64 + -22064) + 28;
  ctx.r8.u64 = uint32_t(ctx.r9.u32 << 4);
  const int64_t r27 = int64_t(-2113470464) + -28864;  // 0x82068F40
  uint64_t r28 = ctx.r6.u64;
  const uint64_t r31 = ctx.r3.u64;
  ctx.r6.u64 = base[uint32_t(ctx.r8.u32 + ctx.r7.u32)];
  uint64_t r29 = ctx.r5.u64;
  const uint32_t r30 = uint32_t(int64_t(-2098593792) + -23520);  // 0x82E9A420
  ctx.r3.u64 = Load32(base, r30);

  if (ctx.r6.u32 == 1) {
    ctx.r10.u64 = uint32_t(ctx.r4.u32 << 2);
    ctx.r9.s64 = r27 + -52;
    ctx.r4.u64 = r31;
    ctx.r5.u64 = Load32(base, ctx.r10.u32 + ctx.r9.u32);
    ctx.lr = 0x82518A38;
    set_u(ctx, base);
    ctx.r8.s64 = r27 + -52;
    ctx.r3.u64 = Load32(base, r30);
    ctx.r7.u64 = uint32_t(uint32_t(r29) << 2);
    ctx.r4.u64 = r31;
    ctx.r5.u64 = Load32(base, ctx.r7.u32 + ctx.r8.u32);
    ctx.lr = 0x82518A50;
    set_v(ctx, base);
    r11 = uint32_t(uint32_t(r31) << 1);
    ctx.r3.s64 = int64_t(r31) + 32;
    ctx.r5.u64 = r31 + r11;
    ctx.r10.u64 = ctx.r3.u64 & 0xFFFFFFFFu;
    ctx.r9.u64 = 0x8000000000000000ull;
    r29 = uint32_t(ctx.r5.u32 << 3);
    ctx.r6.u64 = uint32_t(uint32_t(r28) << 2);
    r28 = ctx.r10.u8 & 0x40 ? 0 : (ctx.r9.u64 >> (ctx.r10.u8 & 0x7F));
    r11 = Load32(base, r30);
    ctx.r4.s64 = r27 + -52;
    ctx.r10.u64 = r29 + r11;
    ctx.r8.u64 = Load32(base, ctx.r6.u32 + ctx.r4.u32);
    ctx.r7.u64 = Load32(base, ctx.r10.u32 + 1164);
    ctx.r7.u64 = (uint32_t(ctx.r8.u32 << 23) & 0x1800000u) | (ctx.r7.u64 & 0xFFFFFFFFFE7FFFFFull);
    Store32(base, ctx.r10.u32 + 1164, ctx.r7.u32);
    ctx.r6.u64 = Load64(base, uint32_t(r11) + 24);
    ctx.r5.u64 = r28 | ctx.r6.u64;
    Store64(base, uint32_t(r11) + 24, ctx.r5.u64);
  } else {
    ctx.r5.s64 = 4;
    ctx.r4.u64 = r31;
    ctx.lr = 0x82518AAC;
    set_u(ctx, base);
    ctx.r5.s64 = 4;
    ctx.r4.u64 = r31;
    ctx.r3.u64 = Load32(base, r30);
    ctx.lr = 0x82518ABC;
    set_v(ctx, base);
    r11 = uint32_t(uint32_t(r31) << 1);
    ctx.r10.s64 = int64_t(r31) + 32;
    ctx.r9.u64 = r31 + r11;
    ctx.r6.u64 = ctx.r10.u64 & 0xFFFFFFFFu;
    r29 = uint32_t(ctx.r9.u32 << 3);
    ctx.r8.s64 = 1;
    ctx.r7.s64 = 1;
    ctx.r5.u64 = 0x8000000000000000ull;
    r28 = ctx.r6.u8 & 0x40 ? 0 : (ctx.r5.u64 >> (ctx.r6.u8 & 0x7F));
    r11 = Load32(base, r30);
    ctx.r10.u64 = r29 + r11;
    ctx.r4.u64 = Load32(base, ctx.r10.u32 + 1164);
    ctx.r4.u64 = (uint32_t(ctx.r7.u32 << 23) & 0x1800000u) | (ctx.r4.u64 & 0xFFFFFFFFFE7FFFFFull);
    Store32(base, ctx.r10.u32 + 1164, ctx.r4.u32);
    ctx.r3.u64 = Load64(base, uint32_t(r11) + 24);
    ctx.r10.u64 = r28 | ctx.r3.u64;
    Store64(base, uint32_t(r11) + 24, ctx.r10.u64);
  }

  ctx.r9.s64 = int8_t(uint8_t(r26));
  ctx.r3.u64 = Load32(base, r30);
  ctx.r10.s64 = -2113667072;  // 0x82040000
  StackStore64(base, ctx.r1.u32 + 80, ctx.r9.u64);
  ctx.fpscr.disableFlushMode();
  const int64_t slot = int64_t(Load64(base, ctx.r1.u32 + 80));
  ctx.f13.f64 = double(slot);
  ctx.r4.u64 = r31;
  ctx.f12.f64 = double(float(ctx.f13.f64));
  ctx.f11.f64 = double(float(ctx.f12.f64 * 0.125));  // the float at 0x8203F6DC is 0.125 (read-only data)
  StackStore32(base, ctx.r1.u32 + 80, std::bit_cast<uint32_t>(float(ctx.f11.f64)));
  ctx.r5.u64 = Load32(base, ctx.r1.u32 + 80);
  ctx.lr = 0x82518B34;
  set_bias(ctx, base);
  ctx.r8.s64 = -2098593792;
  ctx.r10.u64 = Load32(base, r30);
  ctx.r7.s64 = ctx.r8.s64 + -22576;
  r11 = r29 + ctx.r10.u64;
  ctx.r6.u64 = ctx.r10.u64;
  ctx.r10.u64 = Load32(base, ctx.r7.u32 + 292);
  ctx.r5.u64 = Load32(base, uint32_t(r11) + 1172);
  ctx.r4.u64 = uint32_t(ctx.r10.u32 << 2);
  ctx.r3.u64 = Load32(base, ctx.r4.u32 + uint32_t(r27));
  ctx.r5.u64 = (uint32_t(ctx.r3.u32 << 3) & 0x18u) | (ctx.r5.u64 & 0xFFFFFFFFFFFFFFE7ull);
  Store32(base, uint32_t(r11) + 1172, ctx.r5.u32);
  r11 = Load64(base, ctx.r6.u32 + 24);
  ctx.r10.u64 = r28 | r11;
  Store64(base, ctx.r6.u32 + 24, ctx.r10.u64);
  ctx.r1.s64 = ctx.r1.s64 + 144;
}

}  // namespace fnxf_xiii_2::native_sampler_apply
