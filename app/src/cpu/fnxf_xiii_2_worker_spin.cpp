// fnxf_xiii_2 (2026-11-18, fnxf_xiii_2_native_worker_loop / fnxf_xiii_2_worker_spin_us; B1 of
// docs/cpu-bottleneck-proposals-2026-11-18.md): the job workers' loop sub_82886700(scheduler, index), native, so that a
// worker whose queues are empty can stay awake a moment before it sleeps on its event.
//
// The game's loop (read from the generated code, fnxf_xiii_2_recomp.105.cpp):
//   clear my bit in [scheduler+28]; wait on my event ([[scheduler+16] + index*40 + 32], no time-out)
//   while ((level = [scheduler+24]) >= 0) {
//     arg = [scheduler+20]
//     take jobs from my own list, then from the shared one (sub_82886250(queue [scheduler+12], level, list)), and run
//       each through [scheduler+36](index, node, arg)
//     clear my bit; wait on my event
//   }
// The main thread's dispatch sub_82886578 sets the level and the workers' bits, signals their events, runs jobs itself
// and then loops Sleep(0) until every bit is clear: per level with work for a worker that is a sleep and a wake-up of
// that worker (537 levels a frame in New Bodhum, R1), and the main thread waiting for a worker that has not woken yet.
//
// With fnxf_xiii_2_worker_spin_us > 0 the worker, after clearing its bit, watches the bit for that long (giving the core up
// between looks, rex_spin_hint) and only then waits. It ALWAYS waits on the event afterwards, also when it saw its
// bit set: the dispatch signals the event right after setting the bit, so the wait returns at once, and the event is
// never left signalled (a wake-up nobody asked for would read level -1 and leave the loop). With 0 the loop is the
// game's, statement for statement.
#include <rex/cvar.h>
#include <rex/once.h>  // fnxf_xiii_2 (2026-12-28, from mf2_nx)
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/ppc/func.h>

#include <atomic>
#include <chrono>
#include <cstdint>

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_native_worker_loop, false, "fnxf_xiii_2",
                    "The job workers' loop (sub_82886700) native, needed for fnxf_xiii_2_worker_spin_us. Same behaviour")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_INT32(fnxf_xiii_2_worker_spin_us, 0, "fnxf_xiii_2",
                     "With fnxf_xiii_2_native_worker_loop: a job worker with nothing left watches for new work this many "
                     "microseconds (yielding) before it sleeps on its event. 0 = sleeps at once, as the game")
    .range(0, 5000);

// The spin now, in microseconds; -1 = the cvar's (the in-run A/B, target 23, sets it).
std::atomic<int> g_fnxf_xiii_2_worker_spin_ab_us{-1};

REX_EXTERN(__imp__sub_82886700);
REX_EXTERN(sub_82886250);  // take a job (the hookable name: fnxf_xiii_2_job_diag.cpp may time it)
REX_EXTERN(sub_82B620B0);  // WaitForSingleObject(handle, time-out)
REX_EXTERN(sub_8290FC60);  // the run function every scheduler of the game has at +36 (census: 100 %)
extern "C" void rex_spin_hint();

namespace {
inline uint32_t Load(const uint8_t *base, uint32_t address) {
  return __builtin_bswap32(*reinterpret_cast<const uint32_t *>(base + address));
}
inline void Store(uint8_t *base, uint32_t address, uint32_t value) {
  *reinterpret_cast<uint32_t *>(base + address) = __builtin_bswap32(value);
}
int SpinUs() {
  const int ab = g_fnxf_xiii_2_worker_spin_ab_us.load(std::memory_order_relaxed);
  if (ab >= 0)
    return ab;
  static std::atomic<uint64_t> us_once_{0};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const int us = rex::OnceValue<int>(us_once_, [&] { return REXCVAR_GET(fnxf_xiii_2_worker_spin_us); });
  return us;
}
}  // namespace

extern "C" REX_FUNC(sub_82886700) {
  static std::atomic<int8_t> native_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool native = rex::OnceFlag(native_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_native_worker_loop)); });
  if (!native) {
    __imp__sub_82886700(ctx, base);
    return;
  }
  const uint32_t scheduler = ctx.r3.u32;
  const uint32_t index = ctx.r4.u32;
  // The function's frame (stwu r1,-160(r1)): the callees build theirs below it.
  const uint32_t caller_r1 = ctx.r1.u32;
  Store(base, caller_r1 - 160, caller_r1);
  ctx.r1.u64 = caller_r1 - 160;

  uint32_t *const busy = reinterpret_cast<uint32_t *>(base + scheduler + 28);  // a big-endian word
  const uint32_t bit = __builtin_bswap32(1u << (index & 31));
  const auto wait = [&] {
    ctx.r3.u64 = Load(base, Load(base, scheduler + 16) + index * 40 + 32);
    ctx.r4.s64 = -1;
    sub_82B620B0(ctx, base);
  };

  __atomic_fetch_and(busy, ~bit, __ATOMIC_SEQ_CST);
  wait();
  int32_t level = int32_t(Load(base, scheduler + 24));
  while (level >= 0) {
    const uint32_t argument = Load(base, scheduler + 20);
    int32_t list = int32_t(index);
    for (;;) {
      ctx.r3.u64 = Load(base, scheduler + 12);
      ctx.r4.u64 = uint32_t(level);
      ctx.r5.s64 = list;
      sub_82886250(ctx, base);
      const uint32_t node = ctx.r3.u32;
      if (node) {
        const uint32_t run = Load(base, scheduler + 36);
        ctx.r4.u64 = node;
        ctx.r5.u64 = argument;
        ctx.r3.u64 = index;
        if (run == 0x8290FC60u) [[likely]]
          sub_8290FC60(ctx, base);
        else
          rex::runtime::ResolveIndirectFunction(run)(ctx, base);
        continue;
      }
      if (list == -1)
        break;
      list = -1;
    }
    __atomic_fetch_and(busy, ~bit, __ATOMIC_SEQ_CST);
    if (const int us = SpinUs(); us > 0) {
      const auto until = std::chrono::steady_clock::now() + std::chrono::microseconds(us);
      while (!(__atomic_load_n(busy, __ATOMIC_RELAXED) & bit)) {
        rex_spin_hint();
        if (std::chrono::steady_clock::now() >= until)
          break;
      }
    }
    wait();
    level = int32_t(Load(base, scheduler + 24));
  }
  ctx.r1.u64 = caller_r1;
}
