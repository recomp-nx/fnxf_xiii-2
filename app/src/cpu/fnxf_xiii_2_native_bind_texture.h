// fnxf_xiii_2 (2026-11-18): the D3D device's texture + sampler bind sub_8284F548 as native code. In the build since 2026-11-18
// (the hook is fnxf_xiii_2_native_bind_texture.cpp).
//
// The function (read from the generated code, fnxf_xiii_2_recomp.161.cpp; device = r3, stage = r4, texture = r5,
// r6 a 64-bit dirty mask):
//   s = device + (stage + 48) * 24                        // the stage's six fetch-constant words
//   old = [device + (stage + 3230) * 4]                   // the texture bound before
//   if (texture) {
//     the six words at s are rebuilt from the texture's words at +28..+48, each keeping the sampler bits the
//     stage already holds (word 0: mask 0x3FFC00, word 1: 0x800, word 3: 0x7FF80000, word 4: all but 0x3FC, word
//     5: 0x1FF); the two addresses ([texture+32], [texture+48]) go through the game's physical-address form
//     ((((a >> 20) + 512) & 0x1000) + (a & 0x1FFFFFFF)).
//     Two 4-bit fields of word 4 are then limited by per-stage bytes: bits 2-5 = min(texture's, u8 [device + stage
//     + 12356]), bits 6-9 = min(texture's, u8 [device + stage + 12382]) (word 4 is stored three times, as the
//     game's code does).
//     u64 [device+24] |= r6
//   } else {
//     [s] &= ~3
//   }
//   [device + (stage + 3230) * 4] = texture
//   if (old) {                                            // the same ending as D3DDevice_SetTexture (sub_8284BF60)
//     if ([device+11036])            [old+8] = [device+11036]
//     else if ([device+11040] & [old+0]) {                // an 8-byte record into the device's command ring
//       p = [device+13928]; if (p >= [device+13932]) p = sub_82853030(device)       // make room
//       u64 [p] = ((old >> 2) | (bit 31 of the word at r1-112)) : 0xFFFFFFFF
//       [device+13928] = p + 8
//     }
//   }
//
// The stack word: as in sub_8284BF60 the record is built in the frame (r1+80 after stwu r1,-192, so the caller's
// r1-112) without its top bit being written first; the same word is read here and both words are written back.
//
// Written statement for statement from the recompiled function: the same loads and stores in the same order (the
// back chain at r1-192 included), the same store cards (the first five words of the stage are stored without one
// and the sixth marks the card of word 0's page, as the generated code's store-card pass left it), and the same
// values in the volatile registers and lr (r11 and r12 are locals of the recompiled function and stay as they
// were). tools/native_bind_texture_test compares the whole context and the memory after each call.
#pragma once

#include <cstdint>
#include <cstring>

namespace fnxf_xiii_2::native_bind_texture {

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
inline void Card(uint8_t *base, uint32_t ea) { base[ea >> 12] = 0; }
inline void PlainStore32(uint8_t *base, uint32_t ea, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(base + ea, &v, 4);
}
inline void Store32(uint8_t *base, uint32_t ea, uint32_t v) {
  PlainStore32(base, ea, v);
  Card(base, ea);
}
inline void Store64(uint8_t *base, uint32_t ea, uint64_t v) {
  v = __builtin_bswap64(v);
  std::memcpy(base + ea, &v, 8);
  Card(base, ea);
}

// 'make_room' is sub_82853030 (called with ctx and base, r3 the device; it returns the write pointer in r3).
template <class Ctx, class MakeRoom> void Bind(Ctx &ctx, uint8_t *base, MakeRoom &&make_room) {
  ctx.lr = 0x8284F550;
  const uint32_t frame = ctx.r1.u32 - 192;
  PlainStore32(base, frame, ctx.r1.u32);  // stwu r1,-192(r1)
  ctx.r1.u32 = frame;

  uint64_t r11 = uint64_t(ctx.r4.s64 + 3230);
  const uint64_t r31 = ctx.r3.u64;
  const uint32_t r29 = uint32_t(r11) << 2;
  r11 = uint64_t(ctx.r4.s64 + 48) * 24u;
  const uint32_t r28 = Load32(base, r29 + ctx.r3.u32);  // the texture bound before

  if (ctx.r5.u32 != 0) {
    uint64_t r27 = Load32(base, ctx.r5.u32 + 48);
    r11 = r11 + ctx.r3.u64;
    const uint32_t s = uint32_t(r11);
    ctx.r7.u64 = Load32(base, ctx.r5.u32 + 32);
    ctx.r9.u64 = uint32_t(r27) >> 20;
    const uint64_t r26 = Load32(base, ctx.r5.u32 + 44);
    ctx.r10.u64 = ctx.r7.u32 >> 20;
    uint64_t r25 = Load32(base, ctx.r5.u32 + 28);
    ctx.r9.s64 = ctx.r9.s64 + 512;
    const uint64_t r24 = Load32(base, ctx.r5.u32 + 36);
    ctx.r10.s64 = ctx.r10.s64 + 512;
    const uint64_t r22 = Load32(base, s + 0);
    const uint64_t r30 = ctx.r7.u32 & 0x1FFFFFFFu;
    const uint64_t r21 = Load32(base, s + 12);
    ctx.r8.u64 = ctx.r9.u32 & 0x1000u;
    const uint64_t r20 = Load32(base, s + 20);
    ctx.r3.u64 = ctx.r10.u32 & 0x1000u;
    uint64_t r23 = Load32(base, ctx.r5.u32 + 40);
    ctx.r9.u64 = r31 + ctx.r4.u64;
    ctx.r4.u64 = Load32(base, s + 16);
    ctx.r7.u64 = uint32_t(r27) & 0x1FFFFE00u;
    r27 = Load32(base, s + 4);
    ctx.r10.u64 = r26;
    PlainStore32(base, s + 8, uint32_t(r24));
    ctx.r7.u64 = ctx.r8.u64 + ctx.r7.u64;
    ctx.r3.u64 = ctx.r3.u64 + r30;
    ctx.r10.u64 = ((ctx.r4.u32 | (ctx.r4.u64 << 32)) & 0xFFFFFFFFFFFFFC03ull) | (ctx.r10.u64 & 0x3FC);
    ctx.r8.u64 = base[ctx.r9.u32 + 12356];
    r25 = (uint32_t(r22) & 0x3FFC00u) | (r25 & 0xFFFFFFFFFFC003FFull);
    ctx.r3.u64 = (uint32_t(r27) & 0x800u) | (ctx.r3.u64 & 0xFFFFFFFFFFFFF7FFull);
    PlainStore32(base, s + 16, ctx.r10.u32);
    r23 = (uint32_t(r21) & 0x7FF80000u) | (r23 & 0xFFFFFFFF8007FFFFull);
    PlainStore32(base, s + 0, uint32_t(r25));
    ctx.r7.u64 = (uint32_t(r20) & 0x1FFu) | (ctx.r7.u64 & 0xFFFFFFFFFFFFFE00ull);
    PlainStore32(base, s + 4, ctx.r3.u32);
    ctx.r4.u64 = (uint32_t(r26) >> 2) & 0xFu;
    PlainStore32(base, s + 12, uint32_t(r23));
    PlainStore32(base, s + 20, ctx.r7.u32);
    Card(base, s);  // one card for the six words: word 0's page
    if (ctx.r4.u32 > ctx.r8.u32) {
      ctx.r8.u64 = uint32_t(r26);
      ctx.r8.u64 = (ctx.r8.u32 >> 2) & 0xFu;
    }
    ctx.r7.u64 = Load32(base, ctx.r5.u32 + 44);
    ctx.r10.u64 = (uint32_t(ctx.r8.u32 << 2) & 0x3Cu) | (ctx.r10.u64 & 0xFFFFFFFFFFFFFFC3ull);
    ctx.r9.u64 = base[ctx.r9.u32 + 12382];
    ctx.r8.u64 = (ctx.r7.u32 >> 6) & 0xFu;
    Store32(base, s + 16, ctx.r10.u32);
    if (ctx.r8.u32 < ctx.r9.u32) ctx.r9.u64 = ctx.r8.u64;
    ctx.r8.u64 = Load64(base, uint32_t(r31) + 24);
    ctx.r10.u64 = (uint32_t(ctx.r9.u32 << 6) & 0x3C0u) | (ctx.r10.u64 & 0xFFFFFFFFFFFFFC3Full);
    ctx.r9.u64 = ctx.r8.u64 | ctx.r6.u64;
    Store32(base, s + 16, ctx.r10.u32);
    Store64(base, uint32_t(r31) + 24, ctx.r9.u64);
  } else {
    const uint32_t s = uint32_t(r11) + uint32_t(r31);
    ctx.r10.u64 = Load32(base, s);
    ctx.r10.u64 = ctx.r10.u32 & 0xFFFFFFFCu;
    Store32(base, s, ctx.r10.u32);
  }

  Store32(base, r29 + uint32_t(r31), ctx.r5.u32);
  if (r28 != 0) {
    const uint32_t stamp = Load32(base, uint32_t(r31) + 11036);
    if (stamp != 0) {
      Store32(base, r28 + 8, stamp);
    } else {
      ctx.r10.u64 = Load32(base, r28 + 0);
      if ((Load32(base, uint32_t(r31) + 11040) & ctx.r10.u32) != 0) {
        const uint32_t limit = Load32(base, uint32_t(r31) + 13932);
        ctx.r3.u64 = Load32(base, uint32_t(r31) + 13928);
        if (!(ctx.r3.u32 < limit)) {
          ctx.r3.u64 = r31;
          ctx.lr = 0x8284F6A4;
          make_room(ctx, base);
        }
        uint64_t word = Load32(base, ctx.r1.u32 + 80);
        ctx.r10.s64 = -1;
        ctx.r9.s64 = ctx.r3.s64 + 8;
        word = (r28 >> 2) | (word & 0xFFFFFFFFC0000000ull);
        PlainStore32(base, ctx.r1.u32 + 84, ctx.r10.u32);
        PlainStore32(base, ctx.r1.u32 + 80, uint32_t(word) & 0xBFFFFFFFu);
        Store64(base, ctx.r3.u32, Load64(base, ctx.r1.u32 + 80));
        Store32(base, uint32_t(r31) + 13928, ctx.r9.u32);
      }
    }
  }
  ctx.r1.s64 = ctx.r1.s64 + 192;
}

}  // namespace fnxf_xiii_2::native_bind_texture
