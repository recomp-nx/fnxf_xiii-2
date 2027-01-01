// fnxf_xiii_2 (2026-11-19): core 0 while the main thread waits. The game's main thread, its three job workers and the four
// effect threads all run at priority 0x3B, so the workers are kept off core 0 (mask 0x6) not to take turns with the
// main thread there. With the main thread one step above them (0x3A), nothing at 0x3B can take core 0 from it, and
// the workers may use core 0 as well: they only get it while the main thread is blocked, which is when it waits for
// them (the job-done wait, about 2.4 ms a frame; the effect threads' barrier, about 2 ms).
//
// fnxf_xiii_2_main_thread_above: the main thread at 0x3A. fnxf_xiii_2_workers_on_core0: the job workers on cores 0-2
// (preferring 2). Both default false until measured: in-run A/B target 28 (fnxf_xiii_2_renut_ab_value: 1 the priority
// alone, 2 the workers' cores alone, 0 or 3 both).
//
// The threads make themselves known: the main thread where the frame's first draw loop starts, a worker at its first
// job through the thunk sub_824C2C48 (both from fnxf_xiii_2_half_rate.cpp's hooks).
#include <rex/cvar.h>
#include <rex/once.h>  // fnxf_xiii_2 (2026-12-28, from mf2_nx)
#include <rex/logging.h>

#include <algorithm>
#include <atomic>
#include <cstdint>

#if defined(__SWITCH__)
#include <switch.h>
#endif

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_main_thread_above, false, "fnxf_xiii_2",
                    "The Switch: the game's main thread at priority 0x3A, one step above its job workers and effect "
                    "threads (0x3B), so none of them can take core 0 from it")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(fnxf_xiii_2_core0_main_only, false, "fnxf_xiii_2",
                    "The Switch: the game's four effect threads and the SDK's timer thread on cores 1 and 2 only")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(fnxf_xiii_2_workers_on_core0, false, "fnxf_xiii_2",
                    "The Switch, with fnxf_xiii_2_main_thread_above: the job workers may run on core 0 too (while the "
                    "main thread is blocked)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

extern "C" unsigned g_rex_timer_queue_thread_handle;  // sdk/src/core/timer_queue.cpp

namespace fnxf_xiii_2::core0 {
namespace {
constexpr uint32_t kMaxWorkers = 8;
std::atomic<uint32_t> g_main{0};
std::atomic<uint32_t> g_workers[kMaxWorkers];
std::atomic<uint32_t> g_worker_count{0};
std::atomic<uint32_t> g_effects[kMaxWorkers];
std::atomic<uint32_t> g_effect_count{0};
std::atomic<bool> g_others_off{false};
std::atomic<int> g_state{-1};  // what is applied: bit 0 the priority, bit 1 the workers' cores (-1: nothing yet)

int Configured() {
  static const int value = (REXCVAR_GET(fnxf_xiii_2_main_thread_above) ? 1 : 0) |
                           (REXCVAR_GET(fnxf_xiii_2_workers_on_core0) ? 2 : 0);
  return value;
}

void Set(int state) {
#if defined(__SWITCH__)
  if (const uint32_t main = g_main.load(std::memory_order_relaxed))
    svcSetThreadPriority(main, (state & 1) ? 0x3A : 0x3B);
  const uint32_t n = std::min(g_worker_count.load(std::memory_order_relaxed), kMaxWorkers);
  for (uint32_t i = 0; i < n; ++i)
    if (const uint32_t worker = g_workers[i].load(std::memory_order_relaxed))
      svcSetThreadCoreMask(worker, 2, (state & 2) ? 0x7 : 0x6);
#endif
  g_state.store(state, std::memory_order_relaxed);
}
}  // namespace

// fnxf_xiii_2_core0_main_only: the four effect threads (they make themselves known at their entry function sub_82BE4790) and the
// SDK's timer thread on cores 1-2 only (they are allowed on core 0 otherwise, at the main thread's priority).
// In-run A/B target 29.
void SetOthers(bool off_core0) {
#if defined(__SWITCH__)
  const uint32_t n = std::min(g_effect_count.load(std::memory_order_relaxed), kMaxWorkers);
  for (uint32_t i = 0; i < n; ++i)
    if (const uint32_t effect = g_effects[i].load(std::memory_order_relaxed))
      svcSetThreadCoreMask(effect, 2, off_core0 ? 0x6 : 0x7);
  if (g_rex_timer_queue_thread_handle)
    svcSetThreadCoreMask(g_rex_timer_queue_thread_handle, 2, off_core0 ? 0x6 : 0x7);
#endif
  g_others_off.store(off_core0, std::memory_order_relaxed);
}

void NoteEffectThread() {
#if defined(__SWITCH__)
  thread_local bool known = false;
  if (known)
    return;
  known = true;
  const uint32_t handle = threadGetCurHandle();
  const uint32_t at = g_effect_count.fetch_add(1, std::memory_order_relaxed);
  if (at >= kMaxWorkers)
    return;
  g_effects[at].store(handle, std::memory_order_relaxed);
  static std::atomic<int8_t> configured_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool configured = rex::OnceFlag(configured_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_core0_main_only)); });
  if (configured || g_others_off.load(std::memory_order_relaxed))
    SetOthers(true);
  REXLOG_INFO("[core0] effect thread {} known", at);
#endif
}

// The in-run A/B (target 28).
void Ab(bool on, int value) {
  const int both = (value & 3) ? (value & 3) : 3;
  Set(on ? both : 0);
}

void NoteMainThread() {
#if defined(__SWITCH__)
  thread_local bool known = false;
  if (known)
    return;
  known = true;
  g_main.store(threadGetCurHandle(), std::memory_order_relaxed);
  if (Configured())
    Set(Configured());
  REXLOG_INFO("[core0] the main thread is known; fnxf_xiii_2_main_thread_above {}, fnxf_xiii_2_workers_on_core0 {}",
              (Configured() & 1) != 0, (Configured() & 2) != 0);
#endif
}

void NoteJobThread() {
#if defined(__SWITCH__)
  thread_local bool known = false;
  if (known)
    return;
  known = true;
  const uint32_t handle = threadGetCurHandle();
  if (handle == g_main.load(std::memory_order_relaxed))
    return;
  // the main thread runs jobs too: until it is known, nothing is taken for a worker
  if (g_main.load(std::memory_order_relaxed) == 0) {
    known = false;
    return;
  }
  const uint32_t at = g_worker_count.fetch_add(1, std::memory_order_relaxed);
  if (at >= kMaxWorkers)
    return;
  g_workers[at].store(handle, std::memory_order_relaxed);
  const int state = g_state.load(std::memory_order_relaxed);
  if (state > 0 && (state & 2))
    svcSetThreadCoreMask(handle, 2, 0x7);
  REXLOG_INFO("[core0] job worker {} known", at);
#endif
}

}  // namespace fnxf_xiii_2::core0

// sub_82BE4790: the entry function of the four effect threads (switch_guest_thread_cores names it): each makes itself
// known as it starts. (A hook on the barrier sub_82BE0698 was tried first: only the main thread calls that one.)
#if defined(__aarch64__)
#include <rex/hook.h>
REX_EXTERN(__imp__sub_82BE4790);
extern "C" REX_FUNC(sub_82BE4790) {
  fnxf_xiii_2::core0::NoteEffectThread();
  __imp__sub_82BE4790(ctx, base);
}
#endif
