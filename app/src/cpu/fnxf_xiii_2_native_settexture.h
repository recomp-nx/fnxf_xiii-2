// fnxf_xiii_2 (2026-11-18): D3DDevice_SetTexture (sub_8284BF60) as native code. In the build since 2026-11-18
// (the hook is fnxf_xiii_2_native_settexture.cpp).
//
// The game calls it 10,113 times a frame in New Bodhum on the main thread (0.84 % of that thread's own time; about
// 9,800 of the calls come from sub_8251B768, which sets all 16 stages on every material apply).
//
// The function (read from the generated code, fnxf_xiii_2_recomp.102.cpp; device = r3, stage = r4, texture = r5, r6 an
// offset into the texture's data, r7 a word whose bits 2.. are compared with a per-stage byte, r8 a 64-bit dirty mask):
//   if (texture) {                                        // the stage's fetch constant: where the data is, how much
//     a = [texture+24] + r6
//     [device + (239 - stage) * 8]        = ((((a >> 20) + 512) & 0x1000) + (a & 0x1FFFFFFF))
//     [device + (17 - stage) * 8 + 1780]  = [texture+28] - r6
//     u64 [device+24] |= r8
//   }
//   old = [device + (stage + 3209) * 4]                   // the texture bound before
//   if (old) {
//     if ([device+11036])            [old+8] = [device+11036]
//     else if ([device+11040] & [old+0]) {                // an 8-byte record into the device's command ring
//       p = [device+13928]; if (p >= [device+13932]) p = sub_82853030(device)       // make room
//       u64 [p] = ((old >> 2) | (bit 31 of the word at r1-64)) : 0xFFFFFFFF          // see "the stack word" below
//       [device+13928] = p + 8
//     }
//   }
//   [device + (stage + 3209) * 4] = texture
//   u8 [device + stage + 12904] = r7 >> 2
//   if ((r7 >> 2) != 0 && (r7 >> 2) != u8 [device + stage + 12264])   u64 [device+16] |= 0x80000
//
// The stack word: the game's code builds the ring record in its frame (r1+80 after stwu r1,-144, so the caller's
// r1-64) and never writes the word's top bit first, so bit 31 of whatever that stack word held goes into the
// record. Kept: the same word is read, and the two words are written back to the frame as the game's code does.
//
// Everything the recompiled function leaves is left here too: every guest store (the back chain at r1-144 and the
// two frame words included), a store card for every store outside the stack, and the volatile registers and lr in
// the context (r11 and r12 are locals of the recompiled function and stay as they were). tools/native_settexture_test
// compares the whole context and the memory after each call.
#pragma once

#include <cstdint>
#include <cstring>

namespace fnxf_xiii_2::native_settexture {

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
// Stack stores are plain; every other store marks its page's card (the byte at base + (ea >> 12)).
inline void StackStore32(uint8_t *base, uint32_t ea, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(base + ea, &v, 4);
}
inline void Store32(uint8_t *base, uint32_t ea, uint32_t v) {
  StackStore32(base, ea, v);
  base[ea >> 12] = 0;
}
inline void Store64(uint8_t *base, uint32_t ea, uint64_t v) {
  v = __builtin_bswap64(v);
  std::memcpy(base + ea, &v, 8);
  base[ea >> 12] = 0;
}
inline void Store8(uint8_t *base, uint32_t ea, uint8_t v) {
  base[ea] = v;
  base[ea >> 12] = 0;
}

// 'make_room' is sub_82853030 (called with ctx and base, r3 the device; it returns the write pointer in r3).
template <class Ctx, class MakeRoom> void SetTexture(Ctx &ctx, uint8_t *base, MakeRoom &&make_room) {
  const uint32_t device = ctx.r3.u32;
  const uint32_t stage = ctx.r4.u32;
  const uint32_t texture = ctx.r5.u32;
  const uint32_t flags = ctx.r7.u32;
  ctx.lr = 0x8284BF68;  // as left by the call of the register-save helper
  const uint32_t frame = ctx.r1.u32 - 144;
  StackStore32(base, frame, ctx.r1.u32);  // stwu r1,-144(r1)
  ctx.r1.u32 = frame;

  if (texture != 0) {
    uint64_t r10 = uint64_t(Load32(base, texture + 24)) + ctx.r6.u64;
    const uint64_t r11 = uint64_t(17) - ctx.r4.u64;
    ctx.r5.u64 = Load32(base, texture + 28);
    ctx.r4.s64 = int64_t(r11) + 222;
    const uint32_t top = uint32_t(r10) >> 20;
    ctx.r9.u64 = uint64_t(uint32_t(uint32_t(r11) << 3)) + ctx.r3.u64;
    r10 = uint32_t(r10) & 0x1FFFFFFFu;
    ctx.r10.u64 = r10;
    ctx.r7.u64 = uint32_t(ctx.r4.u32 << 3);
    ctx.r6.u64 = ctx.r5.u64 - ctx.r6.u64;
    Store32(base, ctx.r7.u32 + device, uint32_t(uint64_t((top + 512u) & 0x1000u) + r10));
    Store32(base, ctx.r9.u32 + 1780, ctx.r6.u32);
    Store64(base, device + 24, Load64(base, device + 24) | ctx.r8.u64);
  }

  const uint32_t slot = uint32_t(uint32_t(stage + 3209u) << 2) + device;
  const uint32_t old = Load32(base, slot);
  if (old != 0) {
    const uint32_t stamp = Load32(base, device + 11036);
    if (stamp != 0) {
      Store32(base, old + 8, stamp);
    } else {
      ctx.r10.u64 = Load32(base, old);
      if ((Load32(base, device + 11040) & ctx.r10.u32) != 0) {
        const uint32_t limit = Load32(base, device + 13932);
        ctx.r3.u64 = Load32(base, device + 13928);
        if (!(ctx.r3.u32 < limit)) {
          ctx.r3.u64 = device;
          ctx.lr = 0x8284C020;
          make_room(ctx, base);
        }
        const uint32_t word = ((old >> 2) | (Load32(base, frame + 80) & 0xC0000000u)) & 0xBFFFFFFFu;
        ctx.r10.s64 = -1;
        ctx.r9.s64 = ctx.r3.s64 + 8;
        StackStore32(base, frame + 84, 0xFFFFFFFFu);
        StackStore32(base, frame + 80, word);
        Store64(base, ctx.r3.u32, uint64_t(word) << 32 | 0xFFFFFFFFu);
        Store32(base, device + 13928, ctx.r9.u32);
      }
    }
  }

  Store32(base, slot, texture);
  const uint32_t kind = flags >> 2;
  ctx.r9.u64 = kind & 0xFFu;
  ctx.r10.u64 = kind;
  const uint32_t per_stage = device + stage;  // the recompiled code adds in 64 bits and uses the low 32
  Store8(base, per_stage + 12904, uint8_t(kind));
  if (kind != 0 && kind != base[uint32_t(per_stage + 12264)])
    Store64(base, device + 16, Load64(base, device + 16) | 0x80000u);
  ctx.r1.s64 = ctx.r1.s64 + 144;
}

}  // namespace fnxf_xiii_2::native_settexture
