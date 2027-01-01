// fnxf_xiii_2 (2026-12-30): Direct3D's state setters replaced by our own (fnxf_xiii_2_native_device.h): the engine's, the interface's and the movie player's
// calls all come here. Made by _claude/d3d_1230/genhooks.py; each REX_FUNC in full, as the passes over the generated code look for hooks by their text.
#include "fnxf_xiii_2_pch.h"

#include <rex/hook.h>

#include "fnxf_xiii_2_native_device.h"

namespace {
using namespace fnxf_xiii_2::native_device;

struct Memory {
  uint8_t *base;
  uint32_t Read(uint32_t va) const { return REX_LOAD_U32(va); }
  void Write(uint32_t va, uint32_t v) { REX_STORE_U32_C(va, v); }  // (both windows and the store card: rex/ppc/split.h)
};
inline uint32_t A(const auto &r) { return r.u32; }
constexpr uint32_t kAniso[8] = {0, 0, 2, 2, 3, 3, 3, 4};  // the game's table, read-only data
}  // namespace

extern "C" REX_FUNC(sub_82848C80) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Memory m{base};
  Set_82848C80(r, m, A(ctx.r4), A(ctx.r5), A(ctx.r6));
}
extern "C" REX_FUNC(sub_82848CE0) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Memory m{base};
  Set_82848CE0(r, m, A(ctx.r4), A(ctx.r5), A(ctx.r6));
}
REX_EXTERN(__imp__sub_82848E78);
extern "C" REX_FUNC(sub_82848E78) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  if (!CanBind(r)) [[unlikely]]
    return __imp__sub_82848E78(ctx, base);
  Memory m{base};
  Set_82848E78(r, m, A(ctx.r4));
}
REX_EXTERN(__imp__sub_82849080);
extern "C" REX_FUNC(sub_82849080) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  if (!CanBind(r)) [[unlikely]]
    return __imp__sub_82849080(ctx, base);
  Memory m{base};
  Set_82849080(r, m, A(ctx.r4));
}
extern "C" REX_FUNC(sub_82849298) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_82849298(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_82849BA0) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_82849BA0(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_82849BD0) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_82849BD0(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_82849C00) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_82849C00(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_82849C38) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_82849C38(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_82849CC8) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_82849CC8(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_82849D58) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_82849D58(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_82849DE8) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_82849DE8(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_82849E78) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_82849E78(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_82849EE8) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_82849EE8(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_82849F58) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_82849F58(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_82849FC8) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_82849FC8(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A060) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A060(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A0C0) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A0C0(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A1F0) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A1F0(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A2C8) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A2C8(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A308) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A308(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A338) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A338(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A370) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A370(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A3B0) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A3B0(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A3E8) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A3E8(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A418) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A418(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A450) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A450(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A488) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A488(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A4B8) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A4B8(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A4E8) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A4E8(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A520) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A520(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A558) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A558(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A588) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A588(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A5A8) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A5A8(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A5C8) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A5C8(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A5E8) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A5E8(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A608) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A608(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A628) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A628(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A6A8) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A6A8(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A770) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A770(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A868) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A868(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A8A8) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A8A8(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A8E8) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A8E8(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284A928) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284A928(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284ADD0) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284ADD0(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284AE20) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284AE20(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284B160) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284B160(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284B190) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284B190(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284B2C8) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284B2C8(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284B2F8) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284B2F8(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284B360) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284B360(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284B390) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284B390(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284B3C0) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284B3C0(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284B3F0) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284B3F0(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284B420) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284B420(r, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284B440) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284B440(r, A(ctx.r4), A(ctx.r5), kAniso);
}
extern "C" REX_FUNC(sub_8284B540) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284B540(r, A(ctx.r4), A(ctx.r5));
}
extern "C" REX_FUNC(sub_8284B5E8) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284B5E8(r, A(ctx.r4), A(ctx.r5), kAniso);
}
extern "C" REX_FUNC(sub_8284B6E8) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284B6E8(r, A(ctx.r4), A(ctx.r5));
}
extern "C" REX_FUNC(sub_8284B7E0) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284B7E0(r, A(ctx.r4), A(ctx.r5));
}
extern "C" REX_FUNC(sub_8284B888) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284B888(r, A(ctx.r4), A(ctx.r5), kAniso);
}
extern "C" REX_FUNC(sub_8284B9A8) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Set_8284B9A8(r, A(ctx.r4), A(ctx.r5));
}
extern "C" REX_FUNC(sub_8284BA48) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Memory m{base};
  Set_8284BA48(r, m, A(ctx.r4), A(ctx.r5));
}
extern "C" REX_FUNC(sub_8284BAC8) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Memory m{base};
  Set_8284BAC8(r, m, A(ctx.r4), A(ctx.r5));
}
extern "C" REX_FUNC(sub_8284BE68) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Memory m{base};
  const uint32_t p = A(ctx.r4);
  Set_8284BE68(r, Rect{int32_t(m.Read(p)), int32_t(m.Read(p + 4)), int32_t(m.Read(p + 8)), int32_t(m.Read(p + 12))});
}
REX_EXTERN(__imp__sub_8284BF60);
extern "C" REX_FUNC(sub_8284BF60) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  if (!CanBind(r)) [[unlikely]]
    return __imp__sub_8284BF60(ctx, base);
  Memory m{base};
  Set_8284BF60(r, m, A(ctx.r4), A(ctx.r5), A(ctx.r6), A(ctx.r7), ctx.r8.u64);
}
REX_EXTERN(__imp__sub_8284C080);
extern "C" REX_FUNC(sub_8284C080) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  if (!CanBind(r)) [[unlikely]]
    return __imp__sub_8284C080(ctx, base);
  Memory m{base};
  Set_8284C080(r, m, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284C430) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Memory m{base};
  Set_8284C430(r, m, float(ctx.f1.f64), float(ctx.f2.f64), float(ctx.f3.f64), float(ctx.f4.f64), float(ctx.f5.f64), float(ctx.f6.f64));
}
extern "C" REX_FUNC(sub_8284C698) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Memory m{base};
  uint32_t v[6];
  for (uint32_t i = 0; i < 6; i++) v[i] = m.Read(A(ctx.r4) + i * 4);
  Set_8284C698(r, m, v);
}
extern "C" REX_FUNC(sub_8284C738) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Memory m{base};
  Set_8284C738(r, m, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284C7C8) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Memory m{base};
  Set_8284C7C8(r, m, A(ctx.r4), A(ctx.r5));
}
extern "C" REX_FUNC(sub_8284CB58) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Memory m{base};
  Set_8284CB58(r, m, A(ctx.r4));
}
extern "C" REX_FUNC(sub_8284CE30) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  Memory m{base};
  Set_8284CE30(r, m, A(ctx.r4), A(ctx.r5));
}
REX_EXTERN(__imp__sub_8284F548);
extern "C" REX_FUNC(sub_8284F548) {
  REX_SPLIT_JOIN();
  Record r(base + ctx.r3.u32, State(base + ctx.r3.u32, ctx.r3.u32));
  if (!CanBind(r)) [[unlikely]]
    return __imp__sub_8284F548(ctx, base);
  Memory m{base};
  Set_8284F548(r, m, A(ctx.r4), A(ctx.r5), ctx.r6.u64);
}
