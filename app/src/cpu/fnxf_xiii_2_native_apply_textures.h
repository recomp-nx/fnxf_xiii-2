// fnxf_xiii_2 (2026-11-18): the game's "set all 16 texture stages" sub_8251B768 as native code. In the build since 2026-11-18
// (the hook is fnxf_xiii_2_native_apply_textures.cpp).
//
// It runs on every material apply and makes about 9,800 of the 10,113 D3DDevice_SetTexture calls of a frame in New
// Bodhum.
//
// The function (read from the generated code, fnxf_xiii_2_recomp.65.cpp; r3 = an object or 0):
//   for (stage = 0; stage < 16; ++stage) {
//     e = 0x82E9A6B4 + stage * 16                          // the game's table of what each stage should hold
//     texture = [e+8] ? [e+8] + ([0x82E9A42C] << 5) + 40 : 0
//     sub_8284BF60(device = [0x82E9A420], stage, texture, [e+12], [e+16],
//                  0x8000000000000000 >> ((95 - stage) / 3 + 32))        // D3DDevice_SetTexture
//   }
//   sub_82849298([0x82E9A420], r3 ? [r3+4] : 0)
//
// Written statement for statement from the recompiled function: the same loads in the same order (the device
// pointer and the index word are read again for every stage, as the game's code does: SetTexture may be anything),
// the back chain at r1-144, and the same values in the volatile registers and lr around every call (r11 and r12 are
// locals of the recompiled function and stay as they were). tools/native_apply_textures_test compares the whole
// context, the memory and what the two callees were called with.
#pragma once

#include <cstdint>
#include <cstring>

namespace fnxf_xiii_2::native_apply_textures {

inline uint32_t Load32(const uint8_t *base, uint32_t ea) {
  uint32_t v;
  std::memcpy(&v, base + ea, 4);
  return __builtin_bswap32(v);
}

constexpr uint32_t kTable = 0x82E9A6B4u;    // + stage * 16: [+8] texture object, [+12] offset, [+16] kind
constexpr uint32_t kIndex = 0x82E9A42Cu;    // which of the object's 32-byte entries
constexpr uint32_t kDevicePointer = 0x82E9A420u;

// 'set_texture' is sub_8284BF60 and 'finish' sub_82849298, both called with ctx and base as the game's code calls
// them.
template <class Ctx, class SetTexture, class Finish>
void Apply(Ctx &ctx, uint8_t *base, SetTexture &&set_texture, Finish &&finish) {
  ctx.lr = 0x8251B770;
  const uint32_t frame = ctx.r1.u32 - 144;
  const uint32_t back = __builtin_bswap32(ctx.r1.u32);
  std::memcpy(base + frame, &back, 4);  // stwu r1,-144(r1)
  ctx.r1.u32 = frame;

  const uint32_t object = ctx.r3.u32;
  uint32_t entry = kTable;
  for (uint64_t stage = 0; uint32_t(stage) < 16; ++stage) {
    ctx.r10.u64 = Load32(base, entry + 8);
    if (ctx.r10.u32 != 0) {
      const uint64_t index = uint32_t(Load32(base, kIndex) << 5);
      ctx.r5.s64 = int64_t(index + ctx.r10.u64) + 40;
    } else {
      ctx.r5.s64 = 0;
    }
    const uint64_t rest = uint64_t(95) - stage;
    ctx.r6.u64 = Load32(base, entry + 12);
    ctx.r4.u64 = stage;
    entry += 16;
    ctx.r7.u64 = Load32(base, entry);
    ctx.r10.s64 = int64_t(rest * 21846u);
    ctx.r3.u64 = Load32(base, kDevicePointer);
    ctx.r9.s64 = int64_t(uint64_t(ctx.r10.u32 >> 16)) + 32;
    ctx.r8.u64 = ctx.r9.u64 & 0xFFFFFFFFu;
    ctx.r8.u64 = ctx.r8.u8 & 0x40 ? 0 : (0x8000000000000000ull >> (ctx.r8.u8 & 0x7F));
    ctx.lr = 0x8251B7E8;
    set_texture(ctx, base);
  }
  if (object != 0) {
    ctx.r4.u64 = Load32(base, object + 4);
    ctx.r3.u64 = Load32(base, kDevicePointer);
    ctx.lr = 0x8251B808;
  } else {
    ctx.r4.s64 = 0;
    ctx.r3.u64 = Load32(base, kDevicePointer);
    ctx.lr = 0x8251B81C;
  }
  finish(ctx, base);
  ctx.r1.s64 = ctx.r1.s64 + 144;
}

// ---- The same without the stores that change nothing (fnxf_xiii_2_apply_textures_changed) ----
//
// Most of the 16 SetTexture calls of a material apply set what the stage already holds. For one stage,
// D3DDevice_SetTexture (sub_8284BF60, see fnxf_xiii_2_native_settexture.h) does:
//   two fetch-constant words from the texture's words and the offset;  u64 [device+24] |= mask
//   the texture bound before: [old+8] = [device+11036] if that is not 0, else perhaps a record into the command ring
//   the stage's slot = texture;  the stage's kind byte;  perhaps u64 [device+16] |= 0x80000
// Every one of these but the ring record is a store of a value worked out from memory alone, so storing only where
// the value differs leaves the same memory. QuickStage does that and returns false where the ring record would be
// written (then the game's function runs: it repeats the stores already made here, with the same values).
//
// What is not the same as running the function: the store cards of the stores left out (a card says "this page was
// written"; here it was not changed), and the volatile registers and the frame's back chain, which the function
// would leave. ApplyChanged therefore always runs the game's function for the last stage: it leaves the registers,
// lr and the back chain exactly as the last call of the game's loop does (they do not depend on the earlier calls,
// which set every argument register anew). tools/native_apply_textures_test compares the whole context and the
// memory against the game's two functions, and checks that every card the native code marks the game's marks too.
//
// 'leave_clean' (fnxf_xiii_2_apply_textures_leave_clean, NOT exact): also leaves [device+24]'s bit alone when both
// fetch-constant words are unchanged, so that the device's flush does not send them again.
struct Stats {
  uint64_t stages = 0;       // stage calls seen
  uint64_t quick = 0;        // of them done without the function
  uint64_t untouched = 0;    // of them without a single store
  uint64_t mask_only = 0;    // quick stages whose only store was the dirty mask's bit (both words unchanged)
};

inline void Put32(uint8_t *base, uint32_t ea, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(base + ea, &v, 4);
  base[ea >> 12] = 0;  // the store card
}
inline uint64_t Load64(const uint8_t *base, uint32_t ea) {
  uint64_t v;
  std::memcpy(&v, base + ea, 8);
  return __builtin_bswap64(v);
}
inline void Put64(uint8_t *base, uint32_t ea, uint64_t v) {
  v = __builtin_bswap64(v);
  std::memcpy(base + ea, &v, 8);
  base[ea >> 12] = 0;
}

inline bool QuickStage(uint8_t *base, uint32_t device, uint32_t stage, uint32_t texture, uint32_t offset,
                       uint32_t flags, uint64_t mask, bool leave_clean, Stats &stats) {
  uint32_t stores = 0;
  bool only_mask = false;
  if (texture != 0) {
    const uint32_t a = Load32(base, texture + 24) + offset;
    const uint32_t word1 = (((a >> 20) + 512u) & 0x1000u) + (a & 0x1FFFFFFFu);
    const uint32_t word2 = Load32(base, texture + 28) - offset;
    const uint32_t at1 = uint32_t((17u - stage + 222u) << 3) + device;
    const uint32_t at2 = uint32_t((17u - stage) << 3) + device + 1780;
    bool changed = false;
    if (Load32(base, at1) != word1) { Put32(base, at1, word1); changed = true; ++stores; }
    if (Load32(base, at2) != word2) { Put32(base, at2, word2); changed = true; ++stores; }
    if (changed || !leave_clean) {
      const uint64_t dirty = Load64(base, device + 24);
      if ((dirty | mask) != dirty) { Put64(base, device + 24, dirty | mask); only_mask = !changed; ++stores; }
    }
  }
  const uint32_t slot = uint32_t((stage + 3209u) << 2) + device;
  const uint32_t old = Load32(base, slot);
  if (old != 0) {
    const uint32_t stamp = Load32(base, device + 11036);
    if (stamp != 0) {
      if (Load32(base, old + 8) != stamp) { Put32(base, old + 8, stamp); ++stores; }
    } else if ((Load32(base, device + 11040) & Load32(base, old)) != 0) {
      return false;  // a record into the command ring: the game's function
    }
  }
  if (old != texture) { Put32(base, slot, texture); ++stores; }
  const uint32_t kind = flags >> 2;
  const uint32_t per_stage = device + stage;
  if (base[per_stage + 12904] != uint8_t(kind)) {
    base[per_stage + 12904] = uint8_t(kind);
    base[(per_stage + 12904) >> 12] = 0;
    ++stores;
  }
  if (kind != 0 && kind != base[uint32_t(per_stage + 12264)]) {
    const uint64_t flagsword = Load64(base, device + 16);
    if ((flagsword | 0x80000u) != flagsword) { Put64(base, device + 16, flagsword | 0x80000u); ++stores; }
  }
  ++stats.quick;
  stats.untouched += stores == 0;
  stats.mask_only += stores == 1 && only_mask;
  return true;
}

template <class Ctx, class SetTexture, class Finish>
void ApplyChanged(Ctx &ctx, uint8_t *base, SetTexture &&set_texture, Finish &&finish, bool leave_clean, Stats &stats) {
  ctx.lr = 0x8251B770;
  const uint32_t frame = ctx.r1.u32 - 144;
  const uint32_t back = __builtin_bswap32(ctx.r1.u32);
  std::memcpy(base + frame, &back, 4);  // stwu r1,-144(r1)
  ctx.r1.u32 = frame;

  const uint32_t object = ctx.r3.u32;
  uint32_t entry = kTable;
  for (uint64_t stage = 0; uint32_t(stage) < 16; ++stage) {
    ctx.r10.u64 = Load32(base, entry + 8);
    if (ctx.r10.u32 != 0) {
      const uint64_t index = uint32_t(Load32(base, kIndex) << 5);
      ctx.r5.s64 = int64_t(index + ctx.r10.u64) + 40;
    } else {
      ctx.r5.s64 = 0;
    }
    const uint64_t rest = uint64_t(95) - stage;
    ctx.r6.u64 = Load32(base, entry + 12);
    ctx.r4.u64 = stage;
    entry += 16;
    ctx.r7.u64 = Load32(base, entry);
    ctx.r10.s64 = int64_t(rest * 21846u);
    ctx.r3.u64 = Load32(base, kDevicePointer);
    ctx.r9.s64 = int64_t(uint64_t(ctx.r10.u32 >> 16)) + 32;
    ctx.r8.u64 = ctx.r9.u64 & 0xFFFFFFFFu;
    ctx.r8.u64 = ctx.r8.u8 & 0x40 ? 0 : (0x8000000000000000ull >> (ctx.r8.u8 & 0x7F));
    ++stats.stages;
    if (stage < 15 && QuickStage(base, ctx.r3.u32, uint32_t(stage), ctx.r5.u32, ctx.r6.u32, ctx.r7.u32, ctx.r8.u64,
                                 leave_clean, stats))
      continue;
    ctx.lr = 0x8251B7E8;
    set_texture(ctx, base);
  }
  if (object != 0) {
    ctx.r4.u64 = Load32(base, object + 4);
    ctx.r3.u64 = Load32(base, kDevicePointer);
    ctx.lr = 0x8251B808;
  } else {
    ctx.r4.s64 = 0;
    ctx.r3.u64 = Load32(base, kDevicePointer);
    ctx.lr = 0x8251B81C;
  }
  finish(ctx, base);
  ctx.r1.s64 = ctx.r1.s64 + 144;
}

}  // namespace fnxf_xiii_2::native_apply_textures
