// fnxf_xiii_2 (2026-11-18, fnxf_xiii_2_native_biquad): the hook of the game's audio effect filter sub_82A34BB0. What the function
// does, and the native loop, are in fnxf_xiii_2_native_biquad.h.
//
// Proof (tools/native_biquad_test/run.sh, 2026-11-18): the game's function (the generated code) and the native path on
// two identical guest memories under qemu-aarch64: 500,000 trials, 44.7 million samples, 0 to 8 channels, -1 to 47
// frames, input and output the same buffer in half of them, ordinary values, denormals, infinities, quiet and
// signalling NaNs with payloads, any bit pattern; the samples, the state, the descriptors, the stack above r1, the
// store cards and r1 / r14-r31 compared after every call: no difference. The operand order of every multiply and
// fused multiply-add is the one the Switch ELF's __imp__sub_82A34BB0 has.
//
// On the console (run bqv, 2026-11-18, New Bodhum): 1,220,000 calls, 313 million samples, 0 words differ.
//
// fnxf_xiii_2_native_biquad_verify: the same comparison on the console with the game's own data. Every call runs the GAME's
// function for real and the native loop on copies of the same state and input; a "[biquad]" line counts calls,
// samples and words that differ. It must say 0.
#include "fnxf_xiii_2_native_biquad.h"
#include <rex/once.h>  // fnxf_xiii_2 (2026-12-28, from mf2_nx)

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>

#include <atomic>
#include <vector>

// 2026-11-18: both on by default (the user's decision after listening to each; DSP thread 46.1 -> 27.5 % of a core).
REXCVAR_DEFINE_BOOL(fnxf_xiii_2_native_biquad, true, "fnxf_xiii_2",
                    "The audio effect filter sub_82A34BB0 as a native loop (the same bits; 35 % of the audio DSP thread)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(fnxf_xiii_2_native_biquad_fast, true, "fnxf_xiii_2",
                    "With fnxf_xiii_2_native_biquad: the filter's sum kept in double with one operation between two samples "
                    "instead of the game's three rounded ones. NOT the same bits (differences below the last bit of a "
                    "sample per step); several times faster")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(fnxf_xiii_2_native_biquad_verify, false, "fnxf_xiii_2",
                    "Diagnostic: the game's filter runs, the native one runs on copies, and a [biquad] line counts the "
                    "words that differ (must be 0)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

#if defined(__aarch64__)

REX_EXTERN(__imp__sub_82A34BB0);
REX_EXTERN(sub_82B89340);  // takes the effect's coefficients (r3 = effect; returns their address)
REX_EXTERN(sub_82B893B8);  // gives them back

namespace {
using namespace fnxf_xiii_2::native_biquad;

std::atomic<uint64_t> g_calls{0}, g_samples{0}, g_differ{0}, g_in_place{0}, g_other_path{0}, g_left{0};
std::atomic<bool> g_said{false};
}  // namespace

extern "C" REX_FUNC(sub_82A34BB0) {
  static std::atomic<int8_t> on_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool on = rex::OnceFlag(on_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_native_biquad)); });
  static std::atomic<int8_t> verify_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool verify = rex::OnceFlag(verify_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_native_biquad_verify)); });
  if (!on && !verify) {
    __imp__sub_82A34BB0(ctx, base);
    return;
  }
  const Call call = Decode(ctx, base);
  if (!call.native) {  // not valid, bypassed, or buffers the native loop does not take: the game's function
    (call.enabled_path ? g_left : g_other_path).fetch_add(1, std::memory_order_relaxed);
    __imp__sub_82A34BB0(ctx, base);
    return;
  }
  if (!g_said.exchange(true))
    REXLOG_INFO("[biquad] {}: {} channels, {} frames in the first call",
                verify ? "the game's filter, checked against the native one (fnxf_xiii_2_native_biquad_verify)"
                : REXCVAR_GET(fnxf_xiii_2_native_biquad_fast) ? "native filter, the fast form (fnxf_xiii_2_native_biquad_fast)"
                                                         : "native filter (fnxf_xiii_2_native_biquad)",
                call.channels, call.frames);
  if (!verify) {
    static std::atomic<int8_t> fast_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
    const bool fast = rex::OnceFlag(fast_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_native_biquad_fast)); });
    Run(ctx, base, call, sub_82B89340, sub_82B893B8, fast);
    return;
  }

  // The coefficients the game's call is about to use: taken and given back (the pair leaves the effect as it was),
  // with the registers the two calls change put back.
  const auto r3 = ctx.r3, r4 = ctx.r4, r5 = ctx.r5, r6 = ctx.r6, r7 = ctx.r7, r8 = ctx.r8, r9 = ctx.r9, r10 = ctx.r10,
             r11 = ctx.r11, r12 = ctx.r12;
  sub_82B89340(ctx, base);
  const Coefficients k = LoadCoefficients(base + ctx.r3.u32);
  ctx.r3.u64 = call.effect;
  sub_82B893B8(ctx, base);
  ctx.r3 = r3; ctx.r4 = r4; ctx.r5 = r5; ctx.r6 = r6; ctx.r7 = r7; ctx.r8 = r8; ctx.r9 = r9; ctx.r10 = r10;
  ctx.r11 = r11; ctx.r12 = r12;
  thread_local std::vector<uint8_t> state, in, out;
  state.assign(base + call.state_ea, base + call.state_ea + call.state_bytes);
  in.assign(base + call.in_ea, base + call.in_ea + call.bytes);
  if (!call.in_place)
    out.assign(size_t(call.bytes), 0);
  __imp__sub_82A34BB0(ctx, base);
  uint8_t *const mine = call.in_place ? in.data() : out.data();
  Filter(state.data(), in.data(), mine, call.frames, call.channels, k);
  uint64_t differ = 0;
  for (uint64_t i = 0; i < call.bytes; i += 4)
    differ += std::memcmp(mine + i, base + call.out_ea + i, 4) != 0;
  for (uint64_t i = 0; i < call.state_bytes; i += 4)
    differ += std::memcmp(state.data() + i, base + call.state_ea + i, 4) != 0;
  g_samples.fetch_add(call.bytes / 4, std::memory_order_relaxed);
  g_differ.fetch_add(differ, std::memory_order_relaxed);
  if (call.in_place)
    g_in_place.fetch_add(1, std::memory_order_relaxed);
  const uint64_t calls = g_calls.fetch_add(1, std::memory_order_relaxed) + 1;
  if (calls % 2000 == 0)
    REXLOG_INFO("[biquad] verify: {} calls, {} samples, {} words differ; {} in place; {} calls on the game's other "
                "paths, {} left to the game (overlap / address / channels)",
                calls, g_samples.load(), g_differ.load(), g_in_place.load(), g_other_path.load(), g_left.load());
}

#endif  // __aarch64__
