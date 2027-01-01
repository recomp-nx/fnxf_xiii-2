// fnxf_xiii_2 (2026-12-30): the hooks of fnxf_xiii_2_native_anim.h: a key unpacked to a rotation, and between two rotations (3.7 ms of processor time a frame in
// Luxerion with what they called). The same bits as the generated functions: _claude/anim_1230/test, 3 million of each.
#include "fnxf_xiii_2_pch.h"

#include <rex/hook.h>

#include "fnxf_xiii_2_native_anim.h"

extern "C" REX_FUNC(sub_82B0F0D8) { fnxf_xiii_2::native_anim::UnpackRotation(ctx, base); }
extern "C" REX_FUNC(sub_82316C58) { fnxf_xiii_2::native_anim::Slerp(ctx, base); }
