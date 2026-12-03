// fnxf_xiii_2 (2026-11-18, fnxf_xiii_2_diag_call_counts): a measurement, no change in behaviour. How often a frame the game
// calls a handful of functions the CPU documents name (docs/cpu-bottleneck-proposals-2026-11-18.md): the state setters
// and the 16-texture rebind (G1, G2), the physics casts under the global lock, the material parameter loop, the
// run-time name functions, the C runtime's sin / cos. A [calls] report every 10 s in the game log, per frame, split
// into the main thread's calls and the others'.
//
// TEMPORARY: a hook on a function keeps the generated code from calling it directly (tools/direct_calls.py), so this
// file is in the build only for the diagnostic runs and goes out again after them.
#include <rex/cvar.h>
#include <rex/frame_latency.h>
#include <rex/hook.h>
#include <rex/logging.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>

#if defined(__SWITCH__)
#include "profiler/switch_cpu_profiler.h"
#endif

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_diag_call_counts, false, "fnxf_xiii_2",
                    "Diagnostic: calls a frame of a list of game functions (state setters, physics casts, name "
                    "functions ...), the main thread's apart; a [calls] report every 10 s. No change in behaviour")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

#if defined(__aarch64__)

#define FNXF_CALL_COUNT_LIST(X)                                             \
  X(8284BF60, "D3D SetTexture")                                             \
  X(8251B768, "16-texture rebind")                                          \
  X(825189D0, "sampler state apply")                                        \
  X(8284F548, "D3D setter 8284F548")                                        \
  X(82848E78, "D3D constants setter 82848E78")                              \
  X(8284B9A8, "D3D setter 8284B9A8")                                        \
  X(82849080, "D3D constants setter 82849080")                              \
  X(8294DCD8, "constant store 8294DCD8")                                    \
  X(829956D8, "material parameter loop")                                    \
  X(82989B88, "scan 82989B88")                                              \
  X(826AE278, "300-slot scan")                                              \
  X(8287D238, "name hash")                                                  \
  X(82263A58, "strcmp")                                                     \
  X(82250228, "16-byte name copy")                                          \
  X(82A901E0, "physics cast 82A901E0")                                      \
  X(82A90298, "physics cast 82A90298")                                      \
  X(82A90358, "physics cast 82A90358")                                      \
  X(82B50E70, "cos")                                                        \
  X(82B50F50, "sin")                                                        \
  X(82985780, "draw loop 82985780")                                         \
  X(8297B3E0, "light / constant set-up 8297B3E0")                           \
  X(82962FA0, "bounds merge 82962FA0")                                      \
  X(829A4890, "big loop 829A4890")                                          \
  X(8297C850, "8297C850")

#define X(addr, name) REX_EXTERN(__imp__sub_##addr);
FNXF_CALL_COUNT_LIST(X)
#undef X

namespace {

enum Index : uint32_t {
#define X(addr, name) k_##addr,
  FNXF_CALL_COUNT_LIST(X)
#undef X
  kCount
};
const char *const kNames[kCount] = {
#define X(addr, name) #addr " " name,
    FNXF_CALL_COUNT_LIST(X)
#undef X
};
std::atomic<uint64_t> g_main[kCount], g_other[kCount];
std::atomic<int64_t> g_window_start{0};
std::atomic<uint64_t> g_window_swaps{0};
std::atomic<bool> g_reporting{false};

bool On() {
  static const bool on = REXCVAR_GET(fnxf_xiii_2_diag_call_counts);
  return on;
}

bool Main() {
  thread_local int main = -1;
  if (main < 0) {
    char name[48] = {};
#if defined(__SWITCH__)
    os::switch_cpu_profiler::TryGetCurrentThreadName(name, sizeof(name));
#endif
    main = std::strncmp(name, "Main", 4) == 0 ? 1 : 0;
  }
  return main == 1;
}

void Count(uint32_t index) {
  (Main() ? g_main : g_other)[index].fetch_add(1, std::memory_order_relaxed);
  if (index != k_82985780)  // the report from one place, once a draw loop
    return;
  const int64_t now =
      std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
  int64_t start = g_window_start.load(std::memory_order_relaxed);
  if (start == 0) {
    if (g_window_start.compare_exchange_strong(start, now))
      g_window_swaps.store(rex::latency::SwapCount(), std::memory_order_relaxed);
    return;
  }
  if (now - start < 10'000'000'000ll || g_reporting.exchange(true))
    return;
  const uint64_t swaps = rex::latency::SwapCount();
  const uint64_t frames = std::max<uint64_t>(1, swaps - g_window_swaps.exchange(swaps));
  g_window_start.store(now, std::memory_order_relaxed);
  REXLOG_INFO("[calls] {:.1f} s, {} frames: calls a frame (main thread / other threads)", double(now - start) / 1e9,
              frames);
  for (uint32_t i = 0; i < kCount; ++i) {
    const uint64_t m = g_main[i].exchange(0), o = g_other[i].exchange(0);
    REXLOG_INFO("[calls]   {:<44} {:9.1f} / {:9.1f}", kNames[i], double(m) / frames, double(o) / frames);
  }
  g_reporting.store(false);
}

}  // namespace

#define X(addr, name)                 \
  extern "C" REX_FUNC(sub_##addr) {   \
    if (On())                         \
      Count(k_##addr);                \
    __imp__sub_##addr(ctx, base);     \
  }
FNXF_CALL_COUNT_LIST(X)
#undef X

#endif  // __aarch64__
