// fnxf_xiii_2 (2026-11-18, fnxf_xiii_2_native_biquad): the game's audio effect filter sub_82A34BB0 as a native loop. It is the
// hottest function of the audio DSP thread (35 % of that thread in the profile of session 053). No SDK dependency
// here: the hook (fnxf_xiii_2_native_biquad.cpp) and the proof (tools/native_biquad_test) both include this file.
//
// The function (read from the generated code, fnxf_xiii_2_recomp.41.cpp):
//   sub_82A34BB0(r3 = effect, r5 = input descriptor, r7 = output descriptor, r8 = enabled)
//   descriptor: [+0] buffer, [+4] valid (1), [+8] frames.  effect: u16 [+194] channels, [+64] state, 16 bytes a channel
//   if (input.valid != 1) { output.valid = 0; return; }
//   if (!enabled) { memcpy(output.buffer, input.buffer, u16[effect+222] * frames); copy frames and valid; return; }
//   c = sub_82B89340(effect)                      // the five coefficients (floats), taken for the length of the call
//   for each frame, for each channel (samples interleaved):
//       x = in; y = c0 x + c1 s0 + c2 s1 + c3 s2 + c4 s3   (s0, s1 the last two inputs, s2, s3 the last two outputs)
//       out = y; s3 = s2; s1 = s0; s2 = out (read back); s0 = in (read back, AFTER out was stored)
//   sub_82B893B8(effect); output.frames = input.frames; output.valid = input.valid
// Only the enabled path is native; the other two are the game's function.
//
// The same bits as the recompiled code: each fmadds there is double(float(std::fma(a, b, c))) and the fmuls
// double(float(a * b)) (compiled as the instructions named at Step below), in an order that depends on the channel: the game's loop is unrolled over four channels, and
// the unrolled copies add the terms in a different order from the loop for the channels left over, the first of each
// four differently again. The three orders are kept. The channels are independent (own state, own samples), so they
// are done one after the other with the state in registers instead of frame by frame; the read-backs are kept, so
// input and output in the same buffer behave the same. Buffers that overlap any other way, or lie above 0xE0000000,
// are left to the game's function. Every page stored to gets its store card (tools/store_cards.py), as the
// generated code's stores do.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace fnxf_xiii_2::native_biquad {

inline uint32_t LoadU(const uint8_t *p) {
  uint32_t u;
  std::memcpy(&u, p, 4);
  return __builtin_bswap32(u);
}
inline void StoreU(uint8_t *p, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(p, &v, 4);
}
// One instruction each, kept in program order (asm volatile), with the operands where the console build of the game's
// function has them (read from the Switch ELF's __imp__sub_82A34BB0, 2026-11-18): which NaN comes out when two meet
// depends on the order, and a signalling NaN is quieted by fcvt and by arithmetic but not by a plain copy.
//   fmul  s, <state>, <coefficient>          in single precision (GCC made the fmuls one)
//   fmadd d, <coefficient>, <value>, <sum>   in double, then fcvt to single and back
inline double ToD(float v) { double d; asm volatile("fcvt %d0, %s1" : "=w"(d) : "w"(v)); return d; }
inline float ToS(double v) { float d; asm volatile("fcvt %s0, %d1" : "=w"(d) : "w"(v)); return d; }
inline double Fmadd(double n, double m, double a) { double d; asm volatile("fmadd %d0, %d1, %d2, %d3" : "=w"(d) : "w"(n), "w"(m), "w"(a)); return d; }
inline float FmulS(float n, float m) { float d; asm volatile("fmul %s0, %s1, %s2" : "=w"(d) : "w"(n), "w"(m)); return d; }
// The single at 'p' as it is (its bits), and stored as it is: the game's state moves are plain copies.
inline float LoadRaw(const uint8_t *p) {
  const uint32_t u = LoadU(p);
  float f;
  std::memcpy(&f, &u, 4);
  return f;
}
inline void StoreRaw(uint8_t *p, float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  StoreU(p, u);
}
// coefficient * value + sum, rounded to single (fmadds as the recompiled code computes it)
inline double Step(double coefficient, float value, double sum) { return ToD(ToS(Fmadd(coefficient, ToD(value), sum))); }
inline float Last(double coefficient, float value, double sum) { return ToS(Fmadd(coefficient, ToD(value), sum)); }

struct Coefficients {
  float c1s, c3s;                 // the two the single-precision multiplies use
  double c0, c1, c2, c3, c4;
};
inline Coefficients LoadCoefficients(const uint8_t *p) {
  Coefficients k;
  k.c1s = LoadRaw(p + 4);
  k.c3s = LoadRaw(p + 12);
  k.c0 = ToD(LoadRaw(p));
  k.c1 = ToD(k.c1s);
  k.c2 = ToD(LoadRaw(p + 8));
  k.c3 = ToD(k.c3s);
  k.c4 = ToD(LoadRaw(p + 16));
  return k;
}

// 'state': 16 bytes a channel; 'in' / 'out': interleaved big-endian singles (may be the same buffer).
inline void Filter(uint8_t *state, const uint8_t *in, uint8_t *out, int32_t frames, uint32_t channels,
                   const Coefficients &k) {
  if (frames <= 0)
    return;
  const uint32_t in_four = channels & ~3u;  // the channels the game's unrolled loop takes
  const size_t stride = size_t(channels) * 4;
  for (uint32_t c = 0; c < channels; ++c) {
    uint8_t *const st = state + 16 * size_t(c);
    float s0 = LoadRaw(st), s1 = LoadRaw(st + 4), s2 = LoadRaw(st + 8), s3 = LoadRaw(st + 12);
    const uint8_t *x_at = in + 4 * size_t(c);
    uint8_t *y_at = out + 4 * size_t(c);
    if (c >= in_four) {  // the loop for the channels left over
      for (int32_t n = 0; n < frames; ++n, x_at += stride, y_at += stride) {
        const float x = LoadRaw(x_at);
        double t = ToD(FmulS(s0, k.c1s));
        t = Step(k.c4, s3, t);
        t = Step(k.c3, s2, t);
        t = Step(k.c2, s1, t);
        StoreRaw(y_at, Last(k.c0, x, t));
        s3 = s2;
        s1 = s0;
        s2 = LoadRaw(y_at);
        s0 = LoadRaw(x_at);
      }
    } else if ((c & 3) == 0) {  // the first of four
      for (int32_t n = 0; n < frames; ++n, x_at += stride, y_at += stride) {
        const float x = LoadRaw(x_at);
        double t = ToD(FmulS(s2, k.c3s));
        t = Step(k.c4, s3, t);
        t = Step(k.c2, s1, t);
        t = Step(k.c0, x, t);
        StoreRaw(y_at, Last(k.c1, s0, t));
        s3 = s2;
        s1 = s0;
        s2 = LoadRaw(y_at);
        s0 = LoadRaw(x_at);
      }
    } else {  // the other three of four
      for (int32_t n = 0; n < frames; ++n, x_at += stride, y_at += stride) {
        const float x = LoadRaw(x_at);
        double t = ToD(FmulS(s2, k.c3s));
        t = Step(k.c4, s3, t);
        t = Step(k.c2, s1, t);
        t = Step(k.c1, s0, t);
        StoreRaw(y_at, Last(k.c0, x, t));
        s3 = s2;
        s1 = s0;
        s2 = LoadRaw(y_at);
        s0 = LoadRaw(x_at);
      }
    }
    StoreRaw(st, s0);
    StoreRaw(st + 4, s1);
    StoreRaw(st + 8, s2);
    StoreRaw(st + 12, s3);
  }
}

// fnxf_xiii_2_native_biquad_fast: NOT the same bits. The exact loop above is slow for one reason: every sample's output goes
// through three fused multiply-adds, each rounded to single and widened again, before it can be used for the next
// sample (about 57 cycles of latency on the A57; the loads and stores around it hardly matter). Here the sum is kept
// in double with the last output's term added last, so one fused multiply-add stands between two samples:
//     y = (c0 x + c1 x1 + c2 x2 + c4 y2) + c3 y1
// and only the stored sample is rounded to single. The difference to the exact loop is the rounding the game's
// arithmetic adds at every step (below the last bit of a single each time): tools/native_biquad_test/fast.cpp
// measures it. The state goes back to memory as singles at the end of the call, as the game keeps it. Not for input
// and output in the same buffer (the game's read-back of the input would see the output there): the caller uses the
// exact loop then.
inline void FilterFast(uint8_t *state, const uint8_t *in, uint8_t *out, int32_t frames, uint32_t channels,
                       const Coefficients &k) {
  if (frames <= 0)
    return;
  const size_t stride = size_t(channels) * 4;
  for (uint32_t c = 0; c < channels; ++c) {
    uint8_t *const st = state + 16 * size_t(c);
    double x1 = double(LoadRaw(st)), x2 = double(LoadRaw(st + 4)), y1 = double(LoadRaw(st + 8)),
           y2 = double(LoadRaw(st + 12));
    const uint8_t *x_at = in + 4 * size_t(c);
    uint8_t *y_at = out + 4 * size_t(c);
    float last_x = 0.0f;
    for (int32_t n = 0; n < frames; ++n, x_at += stride, y_at += stride) {
      last_x = LoadRaw(x_at);
      const double x = double(last_x);
      const double rest = __builtin_fma(k.c0, x, __builtin_fma(k.c1, x1, __builtin_fma(k.c2, x2, k.c4 * y2)));
      const double y = __builtin_fma(k.c3, y1, rest);
      StoreRaw(y_at, float(y));
      x2 = x1;
      x1 = x;
      y2 = y1;
      y1 = y;
    }
    StoreRaw(st, last_x);
    StoreRaw(st + 4, float(x2));
    StoreRaw(st + 8, float(y1));
    StoreRaw(st + 12, float(y2));
  }
}

inline bool Overlap(uint32_t a, uint64_t a_size, uint32_t b, uint64_t b_size) {
  return uint64_t(a) < uint64_t(b) + b_size && uint64_t(b) < uint64_t(a) + a_size;
}
// The store cards of [ea, ea + size): one byte a 4 KB page, at base + (ea >> 12).
inline void MarkCards(uint8_t *base, uint32_t ea, uint64_t size) {
  if (!size)
    return;
  for (uint64_t page = ea >> 12, last = (uint64_t(ea) + size - 1) >> 12; page <= last; ++page)
    base[page] = 0;
}

// What a call is about, read from its arguments. 'native': the enabled path with buffers the native loop takes.
struct Call {
  uint32_t effect, input, output, in_ea, out_ea, state_ea, channels;
  int32_t frames;
  uint64_t bytes, state_bytes;
  bool in_place, enabled_path, native;
};
template <class Ctx> Call Decode(const Ctx &ctx, const uint8_t *base) {
  Call c{};
  c.effect = ctx.r3.u32;
  c.input = ctx.r5.u32;
  c.output = ctx.r7.u32;
  c.enabled_path = LoadU(base + c.input + 4) == 1 && ctx.r8.s32 != 0;
  if (!c.enabled_path)
    return c;
  c.out_ea = LoadU(base + c.output);
  c.in_ea = LoadU(base + c.input);
  c.channels = (uint32_t(base[c.effect + 194]) << 8) | base[c.effect + 195];
  c.frames = int32_t(LoadU(base + c.input + 8));
  c.state_ea = c.effect + 64;
  c.bytes = c.frames > 0 ? uint64_t(c.frames) * c.channels * 4 : 0;
  c.state_bytes = uint64_t(c.channels) * 16;
  c.in_place = c.out_ea == c.in_ea;
  // more than 8 channels: the state (16 bytes each from +64) would run into the channel count at +194
  c.native = c.channels <= 8 && c.bytes <= (64u << 20) && uint64_t(c.in_ea) + c.bytes < 0xE0000000ull &&
             uint64_t(c.out_ea) + c.bytes < 0xE0000000ull && uint64_t(c.state_ea) + c.state_bytes < 0xE0000000ull &&
             (c.in_place || !Overlap(c.in_ea, c.bytes, c.out_ea, c.bytes)) &&
             !Overlap(c.state_ea, c.state_bytes, c.in_ea, c.bytes) &&
             !Overlap(c.state_ea, c.state_bytes, c.out_ea, c.bytes);
  return c;
}

// The enabled path, native. 'acquire' is sub_82B89340 and 'release' sub_82B893B8 (called with ctx and base, r3 the
// effect, as the game's code calls them).
template <class Ctx, class Acquire, class Release>
void Run(Ctx &ctx, uint8_t *base, const Call &c, Acquire &&acquire, Release &&release, bool fast = false) {
  // The function's frame (stwu r1,-144(r1)), for the two calls.
  const uint32_t caller_r1 = ctx.r1.u32;
  StoreU(base + caller_r1 - 144, caller_r1);
  ctx.r1.u64 = caller_r1 - 144;
  acquire(ctx, base);  // r3 is still the effect
  const Coefficients k = LoadCoefficients(base + ctx.r3.u32);
  if (fast && !c.in_place)
    FilterFast(base + c.state_ea, base + c.in_ea, base + c.out_ea, c.frames, c.channels, k);
  else
    Filter(base + c.state_ea, base + c.in_ea, base + c.out_ea, c.frames, c.channels, k);
  if (c.frames > 0) {
    MarkCards(base, c.out_ea, c.bytes);
    MarkCards(base, c.state_ea, c.state_bytes);
  }
  ctx.r3.u64 = c.effect;
  release(ctx, base);
  StoreU(base + c.output + 8, LoadU(base + c.input + 8));
  StoreU(base + c.output + 4, LoadU(base + c.input + 4));
  base[(c.output + 4) >> 12] = 0;  // the game's code marks the card of the second store only
  ctx.r1.u64 = caller_r1;
}

}  // namespace fnxf_xiii_2::native_biquad
