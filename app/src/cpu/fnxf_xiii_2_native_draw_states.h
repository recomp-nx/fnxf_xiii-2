// fnxf_xiii_2 (2026-12-30): the states of a material straight into the record of the state (rex/ppc/split.h). The engine has for each a function that
// keeps the value in its own record (kState), one of the device object's table (0x8217E1C0: +4 to +144) that keeps it once more (native_draw_state.h's
// kBlend), and under that Direct3D's setters. Here the three are one, only called for a value that is another. The test
// (_claude/draw_state_1227/test5) compares them with the game's functions, all the way down.
#pragma once

#include <bit>
#include <cstdint>

#include "fnxf_xiii_2_native_device.h"
#include "fnxf_xiii_2_native_draw_state.h"

namespace fnxf_xiii_2::native_draw_states {

REX_DEVICE_STORES();
namespace nd = fnxf_xiii_2::native_device;
namespace nds = fnxf_xiii_2::native_draw_state;

constexpr uint32_t kState = 0x82EB'D580u;
constexpr uint32_t kStencilFunctionTable = 0x8206'9C78u, kStencilOperationTable = 0x8206'9CE8u;  // the engine's values as Direct3D's (read-only)
constexpr uint32_t kDepthFunctionTable = 0x8218'2458u, kCullTable = 0x8218'250Cu;

struct Setter {
  uint8_t *const base;
  nd::Record r;
  Setter(uint8_t *base_, uint32_t device) : base(base_), r(base_ + device, nd::State(base_ + device, device)) {}
  void Own8(uint32_t at, uint32_t v) const { nds::Set8(base, kState + at, uint8_t(v)); }
  void Own32(uint32_t at, uint32_t v) const { nds::Set32(base, kState + at, v); }
  void Kept8(uint32_t at, uint32_t v) const { nds::Set8(base, nds::kBlend + at, uint8_t(v)); }
  void Kept32(uint32_t at, uint32_t v) const { nds::Set32(base, nds::kBlend + at, v); }
  uint32_t Table(uint32_t table, uint32_t v) const { return REX_LOAD_U32(table + v * 4); }

  void DepthTest(uint32_t v) {  // sub_82BEFAA8
    Own8(203, v), Kept8(57, v);
    nd::Set_8284A2C8(r, v);
  }
  void DepthFunction(uint32_t v) {  // sub_82BEFAE0
    const uint32_t f = uint32_t(int32_t(int8_t(v)));
    Own8(205, v), Kept32(52, f);
    nd::Set_8284A338(r, Table(kDepthFunctionTable, f));
  }
  void DepthWrite(uint32_t v) {  // sub_82BEFB18
    Own8(202, v), Kept8(56, v);
    nd::Set_8284A308(r, v);
  }
  void Blending(uint32_t v) {  // sub_82BEF748
    if (REX_LOAD_U8(kState + 201) == uint8_t(v)) return;
    Own8(201, v), Kept8(16, v);
    nd::Set_82849C38(r, v);
  }
  // sub_82BEF7B8: one of eight ways to blend. (Its table's words: 8295F450, 8295F3E0.)
  void BlendWay(uint32_t v) {
    Own8(198, v);
    if (v > 7 || v == 5) return;
    Blending(v != 0);
    if (!v) return;
    const uint32_t source = v >= 6 ? 5 : 6, destination = v == 7 ? 0 : v == 3 || v == 4 ? 1 : 7;
    const uint32_t operation = v == 2 || v == 4 || v == 6 ? 4 : 0;
    Kept32(24, source), Kept32(28, destination), Kept32(36, source), Kept32(40, destination), Kept32(20, operation), Kept32(32, operation);
    const uint32_t s = Table(nds::kBlendTable, source), d = Table(nds::kBlendTable, destination), o = Table(nds::kBlendOpTable, operation);
    nd::Word &factors = r.W(0x2FF8);
    const uint32_t was = factors, half = (s & 31) | (o & 7) << 5 | (d & 31) << 8;
    if (const uint32_t now = (was & ~0x1FFF1FFFu) | half | half << 16; now != was) factors = now;
    if (r.W(0x2FFC) >> 31) nd::BlendWrite(r);
  }
  void Culling(uint32_t v) {  // sub_82BEFD60
    Own8(199, v);
    const uint32_t way = uint8_t(v) == 1 ? 1 : uint8_t(v) == 2 ? 2 : 0;
    Kept32(136, way);
    nd::Set_82849BA0(r, Table(kCullTable, way));
  }
  void DepthBias(float bias, float slope) {  // sub_82BEFDC0 (the table's: the first is what Direct3D calls the slope)
    Own32(176, std::bit_cast<uint32_t>(bias)), Own32(180, std::bit_cast<uint32_t>(slope));
    Kept32(60, std::bit_cast<uint32_t>(bias)), Kept32(64, std::bit_cast<uint32_t>(slope));
    nd::Set_8284A6A8(r, std::bit_cast<uint32_t>(bias));
    nd::Set_8284A770(r, std::bit_cast<uint32_t>(slope * std::bit_cast<float>(0x33800001u)));
  }
  void AlphaTest(uint32_t v) {  // sub_82BEF710
    Own8(200, v), Kept8(8, v);
    nd::Set_82849C00(r, v);
  }
  void AlphaReference(uint32_t function, float reference) {  // sub_82BEFB50
    Own8(206, function), Own32(108, std::bit_cast<uint32_t>(reference));
    Kept32(0, function), Kept32(4, std::bit_cast<uint32_t>(reference));
    nd::Set_8284A0C0(r, Table(kStencilFunctionTable, function));
    nd::Set_8284A060(r, uint32_t(rex::ppc::fctidz(double(reference * 255.0f))));
  }
  void ColourMask(uint32_t v) {  // sub_82BEFD30: the same for the four targets
    Own8(208, v), Kept32(44, v & 0xFF);
    v &= 15;
    nd::Set_8284A868(r, v);
    nd::Set_8284A8A8(r, v);
    nd::Set_8284A8E8(r, v);
    nd::Set_8284A928(r, v);
  }
  void StencilTest(uint32_t v) {  // sub_82BEFB98
    Own8(207, v), Kept8(76, v);
    nd::Set_8284A370(r, v);
  }
  void StencilFunction(uint32_t side, uint32_t function, uint32_t reference, uint32_t mask) {  // sub_82BEFBD0
    const uint32_t f = uint32_t(int32_t(int8_t(function))), at = side * 28, value = Table(kStencilFunctionTable, f);
    Own8(192 + side * 3, function), Own8(193 + side * 3, reference);
    Kept32(80 + at, f), Kept32(84 + at, reference), Kept32(88 + at, mask);
    if (side == 0) {
      nd::Set_8284A4B8(r, value);
      nd::Set_8284A5E8(r, reference);
      nd::Set_8284A608(r, mask);
    } else {
      nd::Set_8284A3E8(r, value);
      nd::Set_8284A588(r, reference);
      nd::Set_8284A5A8(r, mask);
    }
  }
  void StencilWrite(uint32_t mask) {  // sub_82BEFC40: both sides
    Own8(209, mask != 0);
    Kept32(92, mask), Kept32(120, mask);
    nd::Set_8284A628(r, mask);
    nd::Set_8284A5C8(r, mask);
  }
  void StencilPass(uint32_t side, uint32_t operation) {  // sub_82BEFCE8: a failed test keeps
    const uint32_t o = uint32_t(int32_t(int8_t(operation))), at = side * 28;
    const uint32_t keep = Table(kStencilOperationTable, 0), pass = Table(kStencilOperationTable, o);
    Own8(194 + side * 3, operation);
    Kept32(96 + at, 0), Kept32(100 + at, 0), Kept32(104 + at, o);
    if (side == 0) {
      nd::Set_8284A4E8(r, keep);
      nd::Set_8284A520(r, keep);
      nd::Set_8284A558(r, pass);
    } else {
      nd::Set_8284A418(r, keep);
      nd::Set_8284A450(r, keep);
      nd::Set_8284A488(r, pass);
    }
  }
};

// The states of the material at 'm', each when it is another than the engine has.
inline void Set(uint8_t *base, uint32_t m, uint32_t draw_flags) {
  Setter set(base, REX_LOAD_U32(nds::kDevice));
  const auto has = [&](uint32_t at, uint32_t v) { return REX_LOAD_U8(kState + at) == uint8_t(v); };
  const uint32_t flags = REX_LOAD_U32(m + 16), blend = REX_LOAD_U8(m + 38);
  if (const uint32_t v = draw_flags & 0x40u ? 0 : (flags >> 6) & 1; !has(203, v)) set.DepthTest(v);
  if (const uint32_t v = REX_LOAD_U8(m + 39); !has(205, v)) set.DepthFunction(v);
  if (const uint32_t v = (flags >> 2) & 1; !has(202, v)) set.DepthWrite(v);
  set.Blending(blend != 8);
  if (!has(198, blend)) set.BlendWay(blend);
  if (const uint32_t v = REX_LOAD_U8(m + 37); !has(199, v)) set.Culling(v);
  {
    const float bias = std::bit_cast<float>(REX_LOAD_U32(m + 28)), slope = std::bit_cast<float>(REX_LOAD_U32(m + 24));
    if (!(std::bit_cast<float>(REX_LOAD_U32(kState + 176)) == bias && std::bit_cast<float>(REX_LOAD_U32(kState + 180)) == slope))
      set.DepthBias(bias, slope);
  }
  if (const uint32_t v = (flags >> 5) & 1; !has(200, v)) set.AlphaTest(v);
  if (const float v = std::bit_cast<float>(REX_LOAD_U32(m + 20)); !has(206, 4) || !(std::bit_cast<float>(REX_LOAD_U32(kState + 108)) == v))
    set.AlphaReference(4, v);
  if (const uint32_t v = flags & 0x800u ? 0 : 15; !has(208, v)) set.ColourMask(v);
  if (const uint32_t v = (flags >> 9) & 1; !has(207, v)) set.StencilTest(v);
  if (flags & 0x200u)
    for (uint32_t side = 0; side < 2; ++side) {
      const uint32_t function = REX_LOAD_U8(m + 43 + side * 3), reference = REX_LOAD_U8(m + 44 + side * 3);
      if (!has(192 + side * 3, function) || !has(193 + side * 3, reference)) set.StencilFunction(side, function, reference, 255);
    }
  const uint32_t write = (flags >> 10) & 1;
  if (!has(209, write)) set.StencilWrite(write ? 255 : 0);
  if (write)
    for (uint32_t side = 0; side < 2; ++side)
      if (const uint32_t operation = REX_LOAD_U8(m + 45 + side * 3); !has(194 + side * 3, operation)) set.StencilPass(side, operation);
}

}  // namespace fnxf_xiii_2::native_draw_states
