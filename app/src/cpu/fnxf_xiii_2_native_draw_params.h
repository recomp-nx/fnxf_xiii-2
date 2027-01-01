// fnxf_xiii_2 (2026-12-27): a material's shader parameters as native code (the second part of the draws' state calls,
// fnxf_xiii_2_native_draw_state.h). The hooks: fnxf_xiii_2_native_draw_state.cpp.
//
//   PixelParameter   sub_82BED5F0: one float4 for a pixel shader's parameter (8294DBD0 through the engine's object at 18232)
//   MaterialConstants sub_82BEE1B8's three lists: the material's float4s and matrices for the vertex shader (82BFB8A0 ->
//                    8294DAC8 / 8294DB40) and for the pixel shader (82BFB7B0, 82BFB958 -> 82BED5F0)
// The engine calls the two parameter objects through their vtables. Their classes are the game's only ones; anything else at
// the pointers goes the generated way. The same words and the same dirty bits as there; the test: _claude/draw_state_1227/test2.
#pragma once

#include "fnxf_xiii_2_native_device.h"

#include <cstdint>
#include <cstring>

namespace fnxf_xiii_2::native_draw_params {

REX_DEVICE_STORES();  // rex/ppc/split.h: what goes to the device marks its lines for the draws' capture

constexpr uint32_t kDevice = 0x82E9'A420u;
constexpr uint32_t kVertexParameters = 0x82EA'7930u, kVertexParametersClass = 0x8217'E578u;
constexpr uint32_t kPixelParameters = 0x82EA'7934u, kPixelParametersClass = 0x8217'E5B8u;
constexpr uint32_t kSceneValues = 0x82EB'D654u;  // -> +28: the scene's float4s

inline bool OwnClasses(uint8_t *base) {
  return REX_LOAD_U32(REX_LOAD_U32(kVertexParameters)) == kVertexParametersClass &&
         REX_LOAD_U32(REX_LOAD_U32(kPixelParameters)) == kPixelParametersClass;
}

struct Vec {
  uint8_t b[16];
};
inline Vec LoadVec(uint8_t *base, uint32_t ea) {
  Vec v;
  std::memcpy(&v, REX_RAW_ADDR(ea & ~15u), 16);
  return v;
}
inline void StoreVec(uint8_t *base, uint32_t ea, const Vec &v) {
  ea &= ~15u;
  REX_SPLIT_STORE16(ea, v, std::memcpy(REX_RAW_ADDR(ea), &v, 16));  // fnxf_xiii_2 (2026-12-27): rex/ppc/split.h
  REX_CARD(ea);
}
// (1 << 63) >> n as srd does it: n's low 7 bits, nothing left from 64 on.
inline uint64_t GroupBit(uint32_t n) {
  n &= 127;
  return n < 64 ? (uint64_t(1) << 63) >> n : 0;
}
// 'count' registers from 'reg' on set in the device, 'groups' the marks the game's code makes for them: only those of groups that became another
// (fnxf_xiii_2_native_device.h). A device that records a command buffer, or a register past the last, as the game's code does it.
inline void Constants(uint8_t *base, uint32_t device, bool pixel, uint32_t reg, const uint8_t *from, uint32_t count, uint64_t groups) {
  if (device == rex::split::g_device_area && REX_LOAD_U32(device + 0x2B1C) && reg + count <= 256) [[likely]] {
    uint8_t *const state = native_device::State(base + device, device);
    groups = native_device::WriteConstants(state, pixel, reg, from, count);
    if (groups)
      reinterpret_cast<native_device::Mark *>(state)[pixel] |= groups;
    return;
  }
  rex::split::BeforeDevice(device);
  for (uint32_t k = 0; k < count; ++k)
    StoreVec(base, device + ((reg + (pixel ? 376u : 120u) + k) << 4), LoadVec(const_cast<uint8_t *>(from) + k * 16, 0));
  const uint32_t marks = device + (pixel ? 8 : 0);
  REX_STORE_U64_C(marks, REX_LOAD_U64(marks) | groups);
}
// The register a shader's parameter 'handle' (from 1) has: its table's entry before.
inline uint32_t Register(uint8_t *base, uint32_t shader, uint32_t handle) {
  return REX_LOAD_U32(REX_LOAD_U32(shader + 8) + handle * 8 - 4);
}

inline void PixelConstant(uint8_t *base, uint32_t shader, uint32_t handle, const Vec &value) {
  if (!handle)
    return;
  const uint32_t reg = Register(base, shader, handle), device = REX_LOAD_U32(kDevice);
  Constants(base, device, true, reg, value.b, 1, GroupBit(reg >> 2));
}
inline void VertexConstant(uint8_t *base, uint32_t shader, uint32_t handle, const Vec &value) {
  if (!handle)
    return;
  const uint32_t reg = Register(base, shader, handle), device = REX_LOAD_U32(kDevice);
  Constants(base, device, false, reg, value.b, 1, GroupBit(reg >> 2));
}
// 8294DB40: four registers in a row, handle 0 too (the entry before the table, as the engine reads it).
inline void VertexMatrix(uint8_t *base, uint32_t shader, uint32_t handle, uint32_t from) {
  const uint32_t reg = Register(base, shader, handle), device = REX_LOAD_U32(kDevice);
  const uint32_t first = reg >> 2, more = (((reg + 3) >> 2) - first) & 127;
  const uint64_t groups = uint64_t((int64_t(1) << 63) >> (more > 63 ? 63 : more));
  Constants(base, device, false, reg, REX_RAW_ADDR(from & ~15u), 4, (first & 127) < 64 ? groups >> (first & 127) : 0);
}

// sub_82BED5F0: r3 the shader, r4 the handle, r5 the value's address.
inline void PixelParameter(PPCContext &ctx, uint8_t *base) {
  if (ctx.r4.u32)
    PixelConstant(base, ctx.r3.u32, ctx.r4.u32, LoadVec(base, ctx.r5.u32));
}

// sub_82BEE1B8 up to its last three calls: r3 the material.
inline void MaterialConstants(uint8_t *base, uint32_t material) {
  const uint32_t vertex_shader = REX_LOAD_U32(material + 120), pixel_shader = REX_LOAD_U32(material + 124);
  const uint32_t scene = REX_LOAD_U32(REX_LOAD_U32(kSceneValues) + 28);
  // 8 bytes each: the handle, +4 the value's place in the scene's, +6 a matrix.
  uint32_t n = REX_LOAD_U8(material + 68);
  for (uint32_t at = REX_LOAD_U32(material + 136); n; --n, at += 8) {
    const uint32_t handle = REX_LOAD_U32(at), from = scene + uint32_t(REX_LOAD_U8(at + 4)) * 16;
    if (REX_LOAD_U8(at + 6))
      VertexMatrix(base, vertex_shader, handle, from);
    else
      VertexConstant(base, vertex_shader, handle, LoadVec(base, from));
  }
  n = REX_LOAD_U8(material + 69);
  for (uint32_t at = REX_LOAD_U32(material + 140); n; --n, at += 8)
    PixelConstant(base, pixel_shader, REX_LOAD_U32(at), LoadVec(base, scene + uint32_t(REX_LOAD_U8(at + 4)) * 16));
  // 20 bytes each: four handles, +16 the matrix's place; its columns.
  n = REX_LOAD_U8(material + 70);
  for (uint32_t at = REX_LOAD_U32(material + 144); n; --n, at += 20) {
    const uint32_t from = scene + uint32_t(REX_LOAD_U8(at + 16)) * 16;
    const Vec row[4] = {LoadVec(base, from), LoadVec(base, from + 16), LoadVec(base, from + 32), LoadVec(base, from + 48)};
    for (uint32_t k = 0; k < 4; ++k) {
      Vec column;
      for (uint32_t j = 0; j < 4; ++j)
        std::memcpy(column.b + j * 4, row[j].b + k * 4, 4);
      PixelConstant(base, pixel_shader, REX_LOAD_U32(at + k * 4), column);
    }
  }
}

}  // namespace fnxf_xiii_2::native_draw_params
