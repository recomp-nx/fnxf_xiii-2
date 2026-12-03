// fnxf_xiii_2 (2026-11-18, fnxf_xiii_2_diag_objects): a measurement, no change in behaviour. The game runs six jobs for each of
// its 96 objects every frame (sub_828FD800 the object's own update, a virtual call; sub_828F7A80 / sub_828F7C60 its
// animation step, phases 0 and 1; sub_828F5AE0 its parts; sub_828F83B0 its scene node's matrix; sub_828F8538 the
// node's update). Are they run for objects nothing draws? The scene's draw loop sub_82985780 calls sub_82985698(scene,
// node) whenever the node of the item it draws changes: a node that call names was drawn in that frame. An object's
// node is [object + 184] (read in sub_828F83B0 and sub_828F8538).
// A [objects] report every 10 s: objects a frame, how many had their node drawn in the frame before, and the time of
// each job kind for drawn and undrawn objects, the main thread's apart.
//
// TEMPORARY: its hooks keep seven functions from being called directly; out of the build after the run.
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

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_diag_objects, false, "fnxf_xiii_2",
                    "Diagnostic: the per-object jobs' time for objects that were drawn and that were not; a [objects] "
                    "report every 10 s. No change in behaviour")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

#if defined(__aarch64__)

#define FNXF_OBJECT_JOBS(X) \
  X(828FD800, "own update (virtual)") \
  X(828F7A80, "animation step 0") \
  X(828F7C60, "animation step 1") \
  X(828F5AE0, "parts") \
  X(828F83B0, "node matrix") \
  X(828F8538, "node update")

#define X(addr, name) REX_EXTERN(__imp__sub_##addr);
FNXF_OBJECT_JOBS(X)
#undef X
REX_EXTERN(__imp__sub_82985698);

namespace {

enum Kind : uint32_t {
#define X(addr, name) k_##addr,
  FNXF_OBJECT_JOBS(X)
#undef X
  kKinds
};
const char *const kNames[kKinds] = {
#define X(addr, name) #addr " " name,
    FNXF_OBJECT_JOBS(X)
#undef X
};

constexpr uint32_t kSlots = 4096;
struct Slot {
  std::atomic<uint32_t> node{0};
  std::atomic<uint64_t> frame{0};  // the swap count when it was last drawn
};
Slot g_drawn[kSlots];
// [kind][drawn][main]: calls and nanoseconds
std::atomic<uint64_t> g_calls[kKinds][2][2], g_ns[kKinds][2][2];
std::atomic<uint64_t> g_draw_marks{0}, g_no_node{0};
std::atomic<int64_t> g_window_start{0};
std::atomic<uint64_t> g_window_swaps{0};
std::atomic<bool> g_reporting{false};

bool On() {
  static const bool on = REXCVAR_GET(fnxf_xiii_2_diag_objects);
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
int64_t NowNs() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
Slot *Find(uint32_t node, bool add) {
  uint32_t i = (node * 2654435761u) >> 20;  // 12 bits
  for (uint32_t probe = 0; probe < 32; ++probe, i = (i + 1) & (kSlots - 1)) {
    uint32_t have = g_drawn[i].node.load(std::memory_order_relaxed);
    if (have == node)
      return &g_drawn[i];
    if (have == 0) {
      if (!add)
        return nullptr;
      if (g_drawn[i].node.compare_exchange_strong(have, node) || have == node)
        return &g_drawn[i];
    }
  }
  return nullptr;
}

void MaybeReport(int64_t now) {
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
  REXLOG_INFO("[objects] {:.1f} s, {} frames; {:.1f} node changes in the draw loops a frame; {:.1f} job calls a frame "
              "whose object has no node",
              double(now - start) / 1e9, frames, double(g_draw_marks.exchange(0)) / frames,
              double(g_no_node.exchange(0)) / frames);
  for (uint32_t k = 0; k < kKinds; ++k) {
    uint64_t c[2][2], n[2][2];
    for (int d = 0; d < 2; ++d)
      for (int m = 0; m < 2; ++m) {
        c[d][m] = g_calls[k][d][m].exchange(0);
        n[d][m] = g_ns[k][d][m].exchange(0);
      }
    const double f = double(frames);
    REXLOG_INFO("[objects]   {:<30} drawn: {:5.1f} objects, {:6.3f} ms a frame ({:6.3f} on main) | not drawn: {:5.1f} "
                "objects, {:6.3f} ms ({:6.3f} on main)",
                kNames[k], double(c[1][0] + c[1][1]) / f, double(n[1][0] + n[1][1]) / f / 1e6, double(n[1][1]) / f / 1e6,
                double(c[0][0] + c[0][1]) / f, double(n[0][0] + n[0][1]) / f / 1e6, double(n[0][1]) / f / 1e6);
  }
  g_reporting.store(false);
}

template <class Call> void Timed(uint32_t kind, uint32_t object, const uint8_t *base, Call &&call) {
  const uint32_t node = __builtin_bswap32(*reinterpret_cast<const uint32_t *>(base + object + 184));
  bool drawn = false;
  if (node >= 0x10000u && node < 0xE0000000u) {
    if (const Slot *s = Find(node, false))
      drawn = s->frame.load(std::memory_order_relaxed) + 2 >= rex::latency::SwapCount();
  } else {
    g_no_node.fetch_add(1, std::memory_order_relaxed);
  }
  const bool main = Main();
  const int64_t t0 = NowNs();
  call();
  const int64_t t1 = NowNs();
  g_calls[kind][drawn][main].fetch_add(1, std::memory_order_relaxed);
  g_ns[kind][drawn][main].fetch_add(uint64_t(t1 - t0), std::memory_order_relaxed);
  if (main && kind == k_828F8538)
    MaybeReport(t1);
}

}  // namespace

#define X(addr, name)                                                             \
  extern "C" REX_FUNC(sub_##addr) {                                               \
    if (!On()) {                                                                  \
      __imp__sub_##addr(ctx, base);                                               \
      return;                                                                     \
    }                                                                             \
    Timed(k_##addr, ctx.r3.u32, base, [&] { __imp__sub_##addr(ctx, base); });     \
  }
FNXF_OBJECT_JOBS(X)
#undef X

// sub_82985698(scene, node): the draw loop moves to another node's items.
extern "C" REX_FUNC(sub_82985698) {
  if (On()) {
    const uint32_t node = ctx.r4.u32;
    if (node >= 0x10000u)
      if (Slot *s = Find(node, true))
        s->frame.store(rex::latency::SwapCount(), std::memory_order_relaxed);
    g_draw_marks.fetch_add(1, std::memory_order_relaxed);
  }
  __imp__sub_82985698(ctx, base);
}

#endif  // __aarch64__
