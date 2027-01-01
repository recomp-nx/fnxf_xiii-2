// fnxf_xiii_2 (2026-11-19, fnxf_xiii_2_half_rate_objects): a COMPROMISE the user allowed on 2026-11-18 to cut the CPU load:
// objects updated every other frame, in two groups that alternate, so every frame carries the same load.
//
// (2026-11-19, later the same day: hooked at the thunk sub_824C2C48, where r3 is the same pointer for all of an
// object's jobs; the jobs themselves get adjusted pointers.)
// The per-object jobs (sub_828FD800 the object's own update, sub_828F7C60 / sub_828F7A80 its animation,
// sub_828F5AE0 its parts) are called through the thunk sub_824C2C48 as (r3 = object, r4 = pointer to an integer
// tick count, the frame's time step). They turn the ticks into seconds themselves and do nothing for 0 ticks, so a
// job left out on one frame is given both frames' ticks on the next: the game's own variable time step.
//
// An object is in group (hash of its address) & 1; on a frame of the other parity its four jobs return at once and
// their ticks are kept; the next call gets its own ticks plus the kept ones, through a word in a small frame the
// hook opens on the guest stack. Never two frames in a row for the same job.
//
// Default since 2026-11-19 (the user's word after looking at it): mode 3 at 30 m, and only while the main thread is
// the limit (fnxf_xiii_2_half_rate_adaptive).
// fnxf_xiii_2_half_rate_objects: 0 off; 1 only objects whose scene node (object + 184) the scene's draw loop did not
// name in the last two frames (sub_82985698(scene, node)): nothing to see; 2 every object (the upper bound, for
// measuring); 3 undrawn objects and objects farther than fnxf_xiii_2_half_rate_distance from the camera.
// In-run A/B target 24 switches it off for the "off" half.
#include <rex/cvar.h>
#include <rex/once.h>  // fnxf_xiii_2 (2026-12-28, from mf2_nx)
#include <rex/frame_latency.h>
#include <rex/hook.h>
#include <rex/logging.h>

#include <fmt/format.h>

#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <chrono>
#include <iterator>
#include <string>
#include <vector>

REXCVAR_DEFINE_INT32(fnxf_xiii_2_half_rate_objects, 0, "fnxf_xiii_2",  // 2026-11-19: off by default (the user: it affects more than thought)
                     "COMPROMISE: objects updated every other frame in two alternating groups (their jobs get both "
                     "frames' time step). 0 off, 1 only objects nothing draws, 2 every object, 3 undrawn and far ones, 4 as 3 "
                     "and the own update (game logic) of every object that is not near the camera")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_DOUBLE(fnxf_xiii_2_half_rate_distance, 30.0, "fnxf_xiii_2",
                      "With fnxf_xiii_2_half_rate_objects = 3: the distance from the camera beyond which a drawn object "
                      "is updated every other frame")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
// fnxf_xiii_2 (2026-11-19, the user: "only when the main thread runs too slow"): the half rate is taken only while the
// main thread itself is the limit. Measured where the frame's first draw loop starts (the main thread): the thread's
// own CPU time since the same point of the frame before (the kernel's count for the thread, so time it waits for
// the GPU, the workers or the display is not in it), smoothed over 16 frames. On above
// fnxf_xiii_2_half_rate_cpu_ms, off again below 90 % of it. WRITTEN BUT NOT TESTED ON THE CONSOLE (the user's word).
REXCVAR_DEFINE_BOOL(fnxf_xiii_2_half_rate_adaptive, true, "fnxf_xiii_2",
                    "fnxf_xiii_2_half_rate_objects only while the main thread's own CPU time a frame is above "
                    "fnxf_xiii_2_half_rate_cpu_ms (false: always)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_DOUBLE(fnxf_xiii_2_half_rate_cpu_ms, 30.0, "fnxf_xiii_2",
                      "With fnxf_xiii_2_half_rate_adaptive: the main thread's CPU milliseconds a frame above which the "
                      "half rate starts (a 30 fps frame is 33.3 ms); it stops again below 90 % of this")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
// fnxf_xiii_2 (2026-11-19, fnxf_xiii_2_draw_skip; the user: "skipping draws when the CPU struggles, starting from far to
// close"): a COMPROMISE. While the main thread is over fnxf_xiii_2_half_rate_cpu_ms, the scene's draw loop leaves out
// the items of nodes farther from the camera than a cut-off (tools/draw_skip.py puts the check into sub_82985780).
// The cut-off starts at fnxf_xiii_2_draw_skip_far and comes nearer by 5 % every 8 frames while the thread stays over
// its budget, never nearer than fnxf_xiii_2_draw_skip_near; it goes back out by 5 % every 8 frames while the thread
// is under 90 % of the budget, and past the far value nothing is left out. Nodes at the origin (the level's own
// pieces) are never left out.
REXCVAR_DEFINE_BOOL(fnxf_xiii_2_draw_skip, false, "fnxf_xiii_2",
                    "COMPROMISE: while the main thread is over fnxf_xiii_2_half_rate_cpu_ms, objects beyond a cut-off "
                    "distance are not drawn; the cut-off moves between fnxf_xiii_2_draw_skip_far and _near")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_DOUBLE(fnxf_xiii_2_shadow_distance, 0.0, "fnxf_xiii_2",
                      "COMPROMISE: while the main thread is over fnxf_xiii_2_half_rate_cpu_ms, objects farther from the "
                      "camera than this many metres cast no shadow (0: off)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(fnxf_xiii_2_diag_loops, false, "fnxf_xiii_2",
                    "Diagnostic: a [loops] report of the frame's draw loops (items, and how often a loop is given the "
                    "same items, matrices and view as in the frame before)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(fnxf_xiii_2_freeze_level_animation, false, "fnxf_xiii_2",
                    "A TEST: while the main thread is over its budget, the animation jobs of the level's own objects "
                    "(node at the origin) are not run at all")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(fnxf_xiii_2_draw_skip_static, true, "fnxf_xiii_2",
                    "fnxf_xiii_2_draw_skip also for the level's own pieces (by the nearest point of their bounding box)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_DOUBLE(fnxf_xiii_2_draw_skip_far, 120.0, "fnxf_xiii_2",
                      "fnxf_xiii_2_draw_skip: where the cut-off starts (metres from the camera)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_DOUBLE(fnxf_xiii_2_draw_skip_near, 40.0, "fnxf_xiii_2",
                      "fnxf_xiii_2_draw_skip: the nearest the cut-off comes (metres from the camera)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_DOUBLE(fnxf_xiii_2_half_rate_logic_near, 8.0, "fnxf_xiii_2",
                      "With fnxf_xiii_2_half_rate_objects = 4: objects nearer to the camera than this keep their own "
                      "update every frame (the player and the party)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_INT32(fnxf_xiii_2_half_rate_undrawn_every, 2, "fnxf_xiii_2",
                     "With fnxf_xiii_2_half_rate_objects 1 or 3: an object nothing draws is updated one frame in this many "
                     "(2 to 8), with the time step of all of them")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(fnxf_xiii_2_half_rate_physics, false, "fnxf_xiii_2",
                    "COMPROMISE, a trial: the world's three physics stages (the jobs sub_82253258, sub_82253378, "
                    "sub_82253408) every other frame with both frames' time step")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(fnxf_xiii_2_half_rate_dump, false, "fnxf_xiii_2",
                    "Diagnostic: [halfrate] dumps of the objects' positions and the scene context (to find the camera)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DECLARE(bool, log_diagnostics);
extern "C" unsigned long long g_fnxf_xiii_2_draws_queued;  // renut_engine/gpu/backend/queued.cpp

#if defined(__SWITCH__)
#include <switch.h>
#endif

namespace fnxf_xiii_2::core0 {
void NoteMainThread();
void NoteJobThread();
}  // namespace fnxf_xiii_2::core0

std::atomic<bool> g_fnxf_xiii_2_shadow_skip_ab_off{false};        // in-run A/B target 32: the draw skip's shadow casters
std::atomic<bool> g_fnxf_xiii_2_freeze_ab_off{false};             // in-run A/B target 31: the level animation freeze
std::atomic<bool> g_fnxf_xiii_2_draw_skip_ab_off{false};          // in-run A/B target 30: the draw skip
std::atomic<bool> g_fnxf_xiii_2_half_rate_ab_off{false};          // in-run A/B target 24: the objects
std::atomic<bool> g_fnxf_xiii_2_half_rate_physics_ab_off{false};  // in-run A/B target 25: the physics stages

#if defined(__aarch64__)

REX_EXTERN(__imp__sub_824C2C48);
REX_EXTERN(__imp__sub_82985698);
REX_EXTERN(__imp__sub_82985780);

namespace {
inline uint32_t Load(const uint8_t *base, uint32_t ea) {
  uint32_t v;
  std::memcpy(&v, base + ea, 4);
  return __builtin_bswap32(v);
}
inline float LoadF(const uint8_t *base, uint32_t ea) { return std::bit_cast<float>(Load(base, ea)); }

constexpr uint32_t kSlots = 8192;
struct Pending {
  std::atomic<uint32_t> key{0};  // object | kind
  std::atomic<int32_t> ticks{0};
  std::atomic<uint32_t> skips{0};  // frames left out in a row
};
Pending g_pending[kSlots];
struct Drawn {
  std::atomic<uint32_t> node{0};
  std::atomic<uint64_t> frame{0};
};
Drawn g_drawn[kSlots];
std::atomic<uint64_t> g_calls{0}, g_skipped{0}, g_far{0}, g_undrawn{0}, g_physics_skipped{0}, g_logic{0};
std::atomic<uint32_t> g_camera[3];  // float bits, set by the scene loop's hook
std::atomic<bool> g_camera_known{false};

Pending *FindPending(uint32_t key) {
  uint32_t i = (key * 2654435761u) >> 19;
  for (uint32_t probe = 0; probe < 64; ++probe, i = (i + 1) & (kSlots - 1)) {
    uint32_t have = g_pending[i].key.load(std::memory_order_relaxed);
    if (have == key)
      return &g_pending[i];
    if (have == 0 && (g_pending[i].key.compare_exchange_strong(have, key) || have == key))
      return &g_pending[i];
  }
  return nullptr;
}
Drawn *FindDrawn(uint32_t node, bool add) {
  uint32_t i = (node * 2654435761u) >> 19;
  for (uint32_t probe = 0; probe < 64; ++probe, i = (i + 1) & (kSlots - 1)) {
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

// Which of an object's pointers holds the scene node at +184: the one the animation jobs are called with.
struct Info {
  std::atomic<uint32_t> key{0};   // the object
  std::atomic<uint32_t> with_node{0};
};
Info g_info[kSlots];
Info *FindInfo(uint32_t object) {
  uint32_t i = (object * 2654435761u) >> 19;
  for (uint32_t probe = 0; probe < 64; ++probe, i = (i + 1) & (kSlots - 1)) {
    uint32_t have = g_info[i].key.load(std::memory_order_relaxed);
    if (have == object)
      return &g_info[i];
    if (have == 0 && (g_info[i].key.compare_exchange_strong(have, object) || have == object))
      return &g_info[i];
  }
  return nullptr;
}
constexpr uint32_t kAnims = 1024;
std::atomic<uint32_t> g_anims[kAnims];
std::atomic<uint32_t> g_anim_count{0};

std::atomic<uint32_t> g_loop{0};          // which of the frame's draw loops is running
std::atomic<uint64_t> g_nodes[4][6];      // [loop][under 15 m, 30, 60, 120, beyond, at the origin]

std::atomic<uint32_t> g_cut{0};      // fnxf_xiii_2_draw_skip: the cut-off distance (float bits; 0 = none)
std::atomic<uint64_t> g_draws_skipped{0}, g_statics_skipped{0}, g_items_skipped{0}, g_frozen{0}, g_shadows_skipped{0};
struct ShadowDiag {
  uint64_t queries = 0, placed = 0, statics = 0, hash_placed = 0, hash_static = 0;
  uint64_t last_placed = 0, last_static = 0, same_placed = 0, same_static = 0, frames = 0;
  uint64_t sum_queries = 0, sum_placed = 0, sum_statics = 0;
} g_shadow;
thread_local bool t_is_main = false;  // set where the frame's first draw loop starts
bool g_diag_loops = false;            // fnxf_xiii_2_diag_loops (main thread only)
uint64_t g_loop_items[8], g_loop_hash[8], g_loop_last[8], g_loop_same[8], g_loop_frames[8], g_loop_view_same[8];
uint64_t g_loop_view[8], g_loop_view_last[8];
uint32_t g_loop_scene[8];
uint64_t g_job_draws[2];
uint64_t g_loop_draws[8], g_loop_draws_at = 0, g_frame_draws_at = 0, g_frame_draws = 0;
std::atomic<bool> g_slow{false};     // the main thread is the limit (fnxf_xiii_2_half_rate_adaptive)
std::atomic<uint32_t> g_cpu_us{0};   // its smoothed CPU time a frame, for the report

int Mode() {
  static std::atomic<uint64_t> mode_once_{0};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const int mode = rex::OnceValue<int>(mode_once_, [&] { return REXCVAR_GET(fnxf_xiii_2_half_rate_objects); });
  static std::atomic<int8_t> adaptive_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool adaptive = rex::OnceFlag(adaptive_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_half_rate_adaptive)); });
  if (g_fnxf_xiii_2_half_rate_ab_off.load(std::memory_order_relaxed))
    return 0;
  return adaptive && !g_slow.load(std::memory_order_relaxed) ? 0 : mode;
}

// The calling thread's CPU time so far, in nanoseconds (0: not known on this platform).
uint64_t ThreadCpuNs() {
#if defined(__SWITCH__)
  uint64_t ticks = 0;
  if (R_FAILED(svcGetInfo(&ticks, InfoType_ThreadTickCount, CUR_THREAD_HANDLE, UINT64_MAX)))
    return 0;
  return armTicksToNs(ticks);
#else
  return 0;
#endif
}

// Once a frame, on the main thread.
void MeasureMainThread() {
  static std::atomic<int8_t> adaptive_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool adaptive = rex::OnceFlag(adaptive_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_half_rate_adaptive)); });
  if (!adaptive)
    return;
  static std::atomic<uint64_t> limit_us_once_{rex::kOnceUnset};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const double limit_us = rex::OnceDouble(limit_us_once_, [&] { return double(REXCVAR_GET(fnxf_xiii_2_half_rate_cpu_ms) * 1000.0); });
  static uint64_t last_cpu = 0;
  static auto last_wall = std::chrono::steady_clock::now();
  static double smooth_us = 0.0;
  const uint64_t cpu = ThreadCpuNs();
  const auto wall = std::chrono::steady_clock::now();
  // without the kernel's count (not the Switch): the whole frame time instead
  const double us = cpu ? double(cpu - last_cpu) / 1000.0
                        : std::chrono::duration<double, std::micro>(wall - last_wall).count();
  const bool first = last_cpu == 0 && cpu != 0;
  last_cpu = cpu;
  last_wall = wall;
  if (first || us <= 0.0 || us > 1.0e6)  // the first frame, or a load: not a frame's work
    return;
  smooth_us = smooth_us == 0.0 ? us : smooth_us + (us - smooth_us) / 16.0;
  g_cpu_us.store(uint32_t(smooth_us), std::memory_order_relaxed);
  if (smooth_us > limit_us)
    g_slow.store(true, std::memory_order_relaxed);
  else if (smooth_us < limit_us * 0.9)
    g_slow.store(false, std::memory_order_relaxed);
  // fnxf_xiii_2_draw_skip's cut-off, every 8 frames
  static std::atomic<int8_t> draw_skip_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool draw_skip = rex::OnceFlag(draw_skip_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_draw_skip)); });
  static uint32_t frames = 0;
  if (draw_skip && (++frames & 7) == 0) {
    static std::atomic<uint64_t> far_once_{0};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
    const float far = rex::OnceValue<float>(far_once_, [&] { return float(REXCVAR_GET(fnxf_xiii_2_draw_skip_far)); });
    static std::atomic<uint64_t> near_once_{0};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
    const float near = rex::OnceValue<float>(near_once_, [&] { return std::min(far, float(REXCVAR_GET(fnxf_xiii_2_draw_skip_near))); });
    float cut = std::bit_cast<float>(g_cut.load(std::memory_order_relaxed));  // 0: nothing left out
    if (smooth_us > limit_us)
      cut = cut == 0.0f ? far : std::max(near, cut * 0.95f);
    else if (smooth_us < limit_us * 0.9 && cut != 0.0f)
      cut = cut * 1.05f > far ? 0.0f : cut * 1.05f;
    g_cut.store(std::bit_cast<uint32_t>(cut), std::memory_order_relaxed);
  }
}

// May this object's jobs be left out on this frame?
// 0: every frame; 1: every other frame (far, or mode 2); 2: an undrawn object (fnxf_xiii_2_half_rate_undrawn_every)
int Eligible(const uint8_t *base, uint32_t with_node, int mode, uint64_t frame) {
  if (mode == 2)
    return 1;
  if (with_node == 0)
    return 0;  // not seen yet which of the object's pointers holds the node
  const uint32_t node = Load(base, with_node + 184);
  if (node < 0x10000u || node >= 0xE0000000u)
    return 0;
  const Drawn *d = FindDrawn(node, false);
  if (!d || d->frame.load(std::memory_order_relaxed) + 2 < frame) {
    return 2;
  }
  if (mode != 3 || !g_camera_known.load(std::memory_order_relaxed))
    return 0;
  static std::atomic<uint64_t> limit_once_{0};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const float limit = rex::OnceValue<float>(limit_once_, [&] { return float(REXCVAR_GET(fnxf_xiii_2_half_rate_distance)); });
  const float x = LoadF(base, node + 96), y = LoadF(base, node + 100), z = LoadF(base, node + 104);
  if (x == 0.0f && y == 0.0f && z == 0.0f)
    return 0;  // no place of its own (the level's own objects sit at the origin)
  const float dx = x - std::bit_cast<float>(g_camera[0].load(std::memory_order_relaxed));
  const float dy = y - std::bit_cast<float>(g_camera[1].load(std::memory_order_relaxed));
  const float dz = z - std::bit_cast<float>(g_camera[2].load(std::memory_order_relaxed));
  if (dx * dx + dy * dy + dz * dz > limit * limit) {
    return 1;
  }
  return 0;
}

}  // namespace

// sub_824C2C48(r3 = object, r4 = pointer pair {function, adjustment}, r5 = pointer to the tick count): the thunk
// every job with a time step is called through (`mr r4,r5; add r3,adjustment,r3; bctr`). The object here is the
// same pointer for all of one object's jobs, which is what the two groups and the kept ticks go by.
extern "C" REX_FUNC(sub_824C2C48) {
  fnxf_xiii_2::core0::NoteJobThread();  // cpu/fnxf_xiii_2_core0.cpp: the job workers make themselves known
  static std::atomic<uint64_t> configured_once_{0};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const int configured = rex::OnceValue<int>(configured_once_, [&] { return REXCVAR_GET(fnxf_xiii_2_half_rate_objects); });
  static std::atomic<int8_t> physics_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool physics = rex::OnceFlag(physics_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_half_rate_physics)); });
  if (configured == 0 && !physics) {
    __imp__sub_824C2C48(ctx, base);
    return;
  }
  const uint32_t function = Load(base, ctx.r4.u32);
  // once per job function that is a 4-instruction virtual thunk: which function it reaches (for the notes)
  static std::atomic<int8_t> log_targets_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool log_targets = rex::OnceFlag(log_targets_once_, [&] { return bool(REXCVAR_GET(log_diagnostics)); });
  if (log_targets) {
    static std::atomic<uint32_t> seen[16];
    static const struct { uint32_t function, slot; } thunks[] = {
        {0x8290F4C0u, 136}, {0x8290F510u, 140}, {0x8290F550u, 0}, {0x82914FB0u, 0}, {0x82914508u, 0},
        {0x82253258u, 260}, {0x82253378u, 268}, {0x82253408u, 272}, {0x828FD800u, 364}};
    for (uint32_t i = 0; i < std::size(thunks); ++i)
      if (thunks[i].function == function && seen[i].load(std::memory_order_relaxed) < 2) {
        seen[i].fetch_add(1, std::memory_order_relaxed);
        const uint32_t self = ctx.r3.u32 + Load(base, ctx.r4.u32 + 4);
        const uint32_t vtable = Load(base, self);
        REXLOG_INFO("[halfrate] job {:08X}: object {:08X} class {:08X}{}", function, self, vtable,
                    thunks[i].slot ? fmt::format(" -> {:08X}", Load(base, vtable + thunks[i].slot)) : std::string());
      }
  }
  uint32_t kind;
  switch (function) {
    case 0x82253258u:
    case 0x82253378u:
    case 0x82253408u: {
      // fnxf_xiii_2_half_rate_physics: the world's three stages (virtual functions 65, 67 and 68 of the object the
      // main thread's own jobs call), all three left out on odd frames and given both frames' ticks on even ones.
      // A TRIAL: not known whether the stages scale with the ticks.
      const int32_t ticks = int32_t(Load(base, ctx.r5.u32));
      if (!physics || ticks <= 0) {
        __imp__sub_824C2C48(ctx, base);
        return;
      }
      static std::atomic<int32_t> kept_ticks[3];
      std::atomic<int32_t> &kept = kept_ticks[function == 0x82253258u ? 0 : function == 0x82253378u ? 1 : 2];
      const int32_t have = kept.load(std::memory_order_relaxed);
      if (!g_fnxf_xiii_2_half_rate_physics_ab_off.load(std::memory_order_relaxed) && have == 0 &&
          (rex::latency::SwapCount() & 1) != 0) {
        kept.store(ticks, std::memory_order_relaxed);
        g_physics_skipped.fetch_add(1, std::memory_order_relaxed);
        return;
      }
      if (have == 0) {
        __imp__sub_824C2C48(ctx, base);
        return;
      }
      kept.store(0, std::memory_order_relaxed);
      const uint32_t r1 = ctx.r1.u32, frame_at = r1 - 96;
      const uint32_t back = __builtin_bswap32(r1), both = __builtin_bswap32(uint32_t(ticks + have));
      std::memcpy(base + frame_at, &back, 4);
      std::memcpy(base + frame_at + 80, &both, 4);
      ctx.r1.u64 = frame_at;
      ctx.r5.u64 = frame_at + 80;
      __imp__sub_824C2C48(ctx, base);
      ctx.r1.u64 = r1;
      return;
    }
  }
  if (configured == 0) {
    __imp__sub_824C2C48(ctx, base);
    return;
  }
  switch (function) {
    case 0x828FD800u: kind = 0; break;  // the object's own update
    case 0x828F7C60u: kind = 1; break;  // animation
    case 0x828F7A80u: kind = 2; break;  // animation
    case 0x828F5AE0u: kind = 3; break;  // parts
    default:
      __imp__sub_824C2C48(ctx, base);
      return;
  }
  const uint32_t object = ctx.r3.u32, ticks_at = ctx.r5.u32;
  const int32_t ticks = int32_t(Load(base, ticks_at));
  Pending *p = (object >= 0x10000u && (object & 3) == 0) ? FindPending(object | kind) : nullptr;
  Info *info = p ? FindInfo(object) : nullptr;
  if (!p || !info || ticks <= 0) {
    __imp__sub_824C2C48(ctx, base);
    return;
  }
  // The node is in the pointer the animation jobs get. The own update and the parts are other parts of the same
  // allocation, each with its own pointer: they go by the animation pointer nearest to them (within 4 KB; the
  // objects are 7 KB and more apart).
  uint32_t with_node = info->with_node.load(std::memory_order_relaxed);
  if (with_node == 0) {
    if (kind == 1 || kind == 2) {
      with_node = object + Load(base, ctx.r4.u32 + 4);
      info->with_node.store(with_node, std::memory_order_relaxed);
      const uint32_t n = g_anim_count.load(std::memory_order_relaxed);
      bool have = false;
      for (uint32_t i = 0; i < n && i < kAnims; ++i)
        have = have || g_anims[i].load(std::memory_order_relaxed) == with_node;
      if (!have) {
        const uint32_t at = g_anim_count.fetch_add(1, std::memory_order_relaxed);
        if (at < kAnims)
          g_anims[at].store(with_node, std::memory_order_relaxed);
      }
    } else {
      const uint32_t n = std::min(g_anim_count.load(std::memory_order_relaxed), kAnims);
      uint32_t best = 0, best_gap = 0x1000;
      for (uint32_t i = 0; i < n; ++i) {
        const uint32_t a = g_anims[i].load(std::memory_order_relaxed);
        const uint32_t gap = a > object ? a - object : object - a;
        if (a && gap < best_gap) {
          best = a;
          best_gap = gap;
        }
      }
      if (best) {
        with_node = best;
        info->with_node.store(best, std::memory_order_relaxed);
      }
    }
  }
  const uint32_t group_by = with_node ? with_node : object;
  // fnxf_xiii_2_freeze_level_animation (a TEST, 2026-11-19: is the swaying grass a bone animation of one of the
  // level's own objects?): the animation jobs of objects whose node sits at the origin are left out altogether
  // while the main thread is over its budget (in-run A/B target 31).
  static std::atomic<int8_t> freeze_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool freeze = rex::OnceFlag(freeze_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_freeze_level_animation)); });
  if (freeze && (kind == 1 || kind == 2) && with_node != 0 && g_slow.load(std::memory_order_relaxed) &&
      !g_fnxf_xiii_2_freeze_ab_off.load(std::memory_order_relaxed)) {
    const uint32_t node = Load(base, with_node + 184);
    if (node >= 0x10000u && node < 0xE0000000u && LoadF(base, node + 96) == 0.0f && LoadF(base, node + 100) == 0.0f &&
        LoadF(base, node + 104) == 0.0f) {
      g_frozen.fetch_add(1, std::memory_order_relaxed);
      return;
    }
  }
  g_calls.fetch_add(1, std::memory_order_relaxed);
  const int mode = Mode();
  const uint64_t frame = rex::latency::SwapCount();
  const int32_t kept = p->ticks.load(std::memory_order_relaxed);
  if (mode != 0) {
    static std::atomic<uint64_t> undrawn_every_once_{0};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
    const uint32_t undrawn_every = rex::OnceValue<uint32_t>(undrawn_every_once_, [&] { return uint32_t(std::clamp(REXCVAR_GET(fnxf_xiii_2_half_rate_undrawn_every), 2, 8)); });
    int rate = Eligible(base, with_node, mode == 4 ? 3 : mode, frame);
    // Mode 4: the own update (game logic) of every object farther than fnxf_xiii_2_half_rate_logic_near from the
    // camera is also halved; its animation and parts keep every frame unless the object is undrawn or far.
    if (mode == 4 && rate == 0 && kind == 0 && with_node != 0) {
      static std::atomic<uint64_t> near_once_{0};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
      const float near = rex::OnceValue<float>(near_once_, [&] { return float(REXCVAR_GET(fnxf_xiii_2_half_rate_logic_near)); });
      const uint32_t node = Load(base, with_node + 184);
      if (node >= 0x10000u && node < 0xE0000000u && g_camera_known.load(std::memory_order_relaxed)) {
        const float x = LoadF(base, node + 96), y = LoadF(base, node + 100), z = LoadF(base, node + 104);
        const float dx = x - std::bit_cast<float>(g_camera[0].load(std::memory_order_relaxed));
        const float dy = y - std::bit_cast<float>(g_camera[1].load(std::memory_order_relaxed));
        const float dz = z - std::bit_cast<float>(g_camera[2].load(std::memory_order_relaxed));
        if ((x != 0.0f || y != 0.0f || z != 0.0f) && dx * dx + dy * dy + dz * dz > near * near) {
          rate = 1;
          g_logic.fetch_add(1, std::memory_order_relaxed);
        }
      }
    }
    const uint32_t every = rate == 2 ? undrawn_every : 2;
    const uint32_t skips = p->skips.load(std::memory_order_relaxed);
    // its turn is one frame in 'every' (which one: by the object's hash); never more than every - 1 in a row
    if (rate != 0 && skips + 1 < every && (uint32_t(frame) + ((group_by * 2654435761u) >> 20)) % every != 0) {
      p->ticks.store(kept + ticks, std::memory_order_relaxed);
      p->skips.store(skips + 1, std::memory_order_relaxed);
      g_skipped.fetch_add(1, std::memory_order_relaxed);
      (rate == 2 ? g_undrawn : g_far).fetch_add(1, std::memory_order_relaxed);
      return;
    }
  }
  p->skips.store(0, std::memory_order_relaxed);
  if (kept == 0) {
    __imp__sub_824C2C48(ctx, base);
    return;
  }
  // both frames' ticks, through a word in a frame of our own on the guest stack
  p->ticks.store(0, std::memory_order_relaxed);
  const uint32_t r1 = ctx.r1.u32, frame_at = r1 - 96;
  const uint32_t back = __builtin_bswap32(r1), both = __builtin_bswap32(uint32_t(ticks + kept));
  std::memcpy(base + frame_at, &back, 4);
  std::memcpy(base + frame_at + 80, &both, 4);
  ctx.r1.u64 = frame_at;
  ctx.r5.u64 = frame_at + 80;
  __imp__sub_824C2C48(ctx, base);
  ctx.r1.u64 = r1;
}

// A scene node (run nd, 2026-11-19): +96 its position (0,0,0 for the level's own pieces, whose geometry is in world
// coordinates), +112 / +128 the minimum and maximum of its bounding box (in the node's own space: world space for the
// level's pieces), +144 the box's centre in world space.
// The distance from the camera to a node: to its position, or for a piece at the origin to the nearest point of its
// box (0 inside it), or to its centre when it has no box. Below 0: not known.
float NodeDistance(const unsigned char *base, unsigned node, bool *placed) {
  const float cx = std::bit_cast<float>(g_camera[0].load(std::memory_order_relaxed));
  const float cy = std::bit_cast<float>(g_camera[1].load(std::memory_order_relaxed));
  const float cz = std::bit_cast<float>(g_camera[2].load(std::memory_order_relaxed));
  float dx, dy, dz;
  const float x = LoadF(base, node + 96), y = LoadF(base, node + 100), z = LoadF(base, node + 104);
  *placed = x != 0.0f || y != 0.0f || z != 0.0f;
  if (*placed) {
    dx = x - cx, dy = y - cy, dz = z - cz;
  } else {
    const float lo[3] = {LoadF(base, node + 112), LoadF(base, node + 116), LoadF(base, node + 120)};
    const float hi[3] = {LoadF(base, node + 128), LoadF(base, node + 132), LoadF(base, node + 136)};
    const float c[3] = {cx, cy, cz};
    float d[3];
    bool box = false, sane = true;
    for (int i = 0; i < 3; ++i) {
      box = box || hi[i] != lo[i];
      sane = sane && std::isfinite(lo[i]) && std::isfinite(hi[i]) && hi[i] >= lo[i];
      d[i] = c[i] < lo[i] ? lo[i] - c[i] : c[i] > hi[i] ? c[i] - hi[i] : 0.0f;
    }
    if (!sane)
      return -1.0f;
    if (!box) {
      const float mx = LoadF(base, node + 144), my = LoadF(base, node + 148), mz = LoadF(base, node + 152);
      if ((mx == 0.0f && my == 0.0f && mz == 0.0f) || !std::isfinite(mx) || !std::isfinite(my) || !std::isfinite(mz))
        return -1.0f;
      d[0] = mx - cx, d[1] = my - cy, d[2] = mz - cz;
    }
    dx = d[0], dy = d[1], dz = d[2];
  }
  const float sq = dx * dx + dy * dy + dz * dz;
  return std::isfinite(sq) ? std::sqrt(sq) : -1.0f;
}

// Is the node beyond fnxf_xiii_2_draw_skip's cut-off?
bool BeyondCut(const unsigned char *base, unsigned node) {
  const float cut = std::bit_cast<float>(g_cut.load(std::memory_order_relaxed));
  if (cut == 0.0f || node < 0x10000u || node >= 0xE0000000u ||
      g_fnxf_xiii_2_draw_skip_ab_off.load(std::memory_order_relaxed))
    return false;
  static std::atomic<int8_t> statics_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool statics = rex::OnceFlag(statics_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_draw_skip_static)); });
  bool placed = false;
  const float d = NodeDistance(base, node, &placed);
  if (d < 0.0f || d <= cut || (!placed && !statics))
    return false;
  (placed ? g_draws_skipped : g_statics_skipped).fetch_add(1, std::memory_order_relaxed);
  return true;
}

// The shadow pass (the main thread's job sub_829158B0 -> sub_82963B00 -> sub_82962FA0, 134 draws a frame in New
// Bodhum) does not go through the submit functions: per group of the scene it asks sub_82986838(group + 64, 17) for
// the group's nodes whose flags [node + 160] have both bits of 17 (the shadow casters), which returns a list
// ([list + 0] the first node pointer, [list + 4] the end). fnxf_xiii_2_draw_skip takes the placed nodes beyond its
// cut-off out of that list after the game's function has made it (the user, 2026-11-19: shadows of moving objects
// beyond the same distance). The game's function itself runs unchanged.
REX_EXTERN(__imp__sub_82986838);
extern "C" REX_FUNC(sub_82986838) {
  const bool shadow_query = ctx.r4.u32 == 17;
  __imp__sub_82986838(ctx, base);
  // fnxf_xiii_2_diag_loops: what the shadow pass is given (per frame: queries, casters of the level and placed ones, a
  // hash of each kind's node pointers and matrices), to see whether its input is the same frame after frame
  if (shadow_query && g_diag_loops && t_is_main && ctx.r3.u32 >= 0x10000u) {
    const uint32_t begin = Load(base, ctx.r3.u32), end = Load(base, ctx.r3.u32 + 4);
    ++g_shadow.queries;
    if (begin >= 0x10000u && end >= begin && end - begin <= 4096 * 4)
      for (uint32_t at = begin; at < end; at += 4) {
        const uint32_t node = Load(base, at);
        if (node < 0x10000u || node >= 0xE0000000u)
          continue;
        const bool placed = LoadF(base, node + 96) != 0.0f || LoadF(base, node + 100) != 0.0f || LoadF(base, node + 104) != 0.0f;
        uint64_t &h = placed ? g_shadow.hash_placed : g_shadow.hash_static;
        ++(placed ? g_shadow.placed : g_shadow.statics);
        h = h * 0x9E3779B97F4A7C15ull + node;
        for (uint32_t o = 48; o < 112; o += 8) {
          uint64_t w;
          std::memcpy(&w, base + node + o, 8);
          h = (h ^ w) * 0x9E3779B97F4A7C15ull;
        }
      }
  }
  // fnxf_xiii_2_shadow_distance (2026-11-19): a cut-off of its own for shadow casters (run lp5: the pass is given 74
  // placed nodes and 10 of the level's pieces a frame): while the main thread is over its budget, placed nodes
  // farther than this cast no shadow, drawn or not. 0: only fnxf_xiii_2_draw_skip's cut-off applies.
  static std::atomic<uint64_t> shadow_distance_once_{0};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const float shadow_distance = rex::OnceValue<float>(shadow_distance_once_, [&] { return float(REXCVAR_GET(fnxf_xiii_2_shadow_distance)); });
  const float own = shadow_distance > 0.0f && g_slow.load(std::memory_order_relaxed) ? shadow_distance : 0.0f;
  const float skip = std::bit_cast<float>(g_cut.load(std::memory_order_relaxed));
  if (!shadow_query || (own == 0.0f && skip == 0.0f) ||
      g_fnxf_xiii_2_shadow_skip_ab_off.load(std::memory_order_relaxed))  // (in-run A/B target 32: the shadow part alone)
    return;
  const uint32_t list = ctx.r3.u32;
  if (list < 0x10000u)
    return;
  const uint32_t begin = Load(base, list), end = Load(base, list + 4);
  if (begin < 0x10000u || end < begin || end - begin > 4096 * 4)
    return;
  uint32_t to = begin;
  for (uint32_t at = begin; at < end; at += 4) {
    const uint32_t node = Load(base, at);
    bool placed = false;
    const float d = node >= 0x10000u && node < 0xE0000000u ? NodeDistance(base, node, &placed) : -1.0f;
    if (d >= 0.0f && placed && ((own != 0.0f && d > own) || BeyondCut(base, node))) {
      g_shadows_skipped.fetch_add(1, std::memory_order_relaxed);
      continue;
    }
    if (to != at)
      std::memcpy(base + to, base + at, 4);
    to += 4;
  }
  if (to != end) {
    const uint32_t be = __builtin_bswap32(to);
    std::memcpy(base + list + 4, &be, 4);
  }
}

// fnxf_xiii_2_diag_loops: which lists the nodes submit themselves to (r4 of the three submit functions), by kind of
// node and by distance from the camera. Only the main thread's submits are counted.
struct ListCount {
  uint32_t list = 0;
  uint64_t placed[4] = {}, statics = 0;  // placed: under 15 m, 30, 60, beyond
};
ListCount g_lists[6];
void NoteSubmit(const unsigned char *base, unsigned node, unsigned list) {
  if (!g_diag_loops || node < 0x10000u || node >= 0xE0000000u)
    return;
  thread_local int main_thread = -1;
  if (main_thread < 0)
    main_thread = 0;  // set to 1 by the draw loop's hook, on the main thread
  if (main_thread != 1 && !t_is_main)
    return;
  ListCount *c = nullptr;
  for (ListCount &l : g_lists)
    if (l.list == list || l.list == 0) {
      l.list = list;
      c = &l;
      break;
    }
  if (!c)
    return;
  bool placed = false;
  const float d = NodeDistance(base, node, &placed);
  if (!placed)
    ++c->statics;
  else
    ++c->placed[d < 15 ? 0 : d < 30 ? 1 : d < 60 ? 2 : 3];
}

// Called by the generated draw loop for every item (tools/draw_skip.py): true = leave the item out. Since the
// submit hooks below (2026-11-19) a far node's items no longer reach the loop; the check stays as the last net.
extern "C" bool FnxfXiii2SkipNodeDraw(const unsigned char *base, unsigned node) noexcept {
  // fnxf_xiii_2_diag_loops: what each of the frame's draw loops is given (items, and a hash of the items' nodes and
  // the nodes' matrices), to see which loop draws the same thing frame after frame
  if (g_diag_loops) {
    const uint32_t l = std::min(g_loop.load(std::memory_order_relaxed), 7u);
    ++g_loop_items[l];
    uint64_t h = g_loop_hash[l] * 0x9E3779B97F4A7C15ull + node;
    if (node >= 0x10000u && node < 0xE0000000u)
      for (uint32_t at = 48; at < 112; at += 8) {
        uint64_t w;
        std::memcpy(&w, base + node + at, 8);
        h = (h ^ w) * 0x9E3779B97F4A7C15ull;
      }
    g_loop_hash[l] = h;
  }
  const float cut = std::bit_cast<float>(g_cut.load(std::memory_order_relaxed));
  if (cut == 0.0f || node < 0x10000u || node >= 0xE0000000u ||
      g_fnxf_xiii_2_draw_skip_ab_off.load(std::memory_order_relaxed) || g_loop.load(std::memory_order_relaxed) != 0)
    return false;  // (only the frame's first loop, the main scene's: the camera is its)
  static std::atomic<int8_t> statics_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool statics = rex::OnceFlag(statics_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_draw_skip_static)); });
  bool placed = false;
  const float d = NodeDistance(base, node, &placed);
  if (d < 0.0f || d <= cut || (!placed && !statics))
    return false;
  (placed ? g_draws_skipped : g_statics_skipped).fetch_add(1, std::memory_order_relaxed);
  return true;
}

// fnxf_xiii_2_draw_skip at the submit (2026-11-19, the user: a true draw distance): a node hands its items to a scene
// through one of three functions (r3 = the node, r4 = the scene's list object): sub_82969DE0 (a model's parts, each
// through sub_82976380 / sub_82977DF0), sub_82969410 (a node with one item; it works out the item's view depth) and
// sub_82969220 (a node's chain of sub-objects). All three end in sub_82985088(list, item), which gives the item the
// list's current node ([list + 4]) and links it into the scene's sorted lists. A node beyond the cut-off returns
// from its submit at once: nothing of it is prepared, sorted or drawn, in any pass (so it casts no shadow either).
// Everything else that reaches sub_82985088 (effects among it) is left out there when the list's current node is
// beyond the cut-off.
REX_EXTERN(__imp__sub_82969DE0);
REX_EXTERN(__imp__sub_82969410);
REX_EXTERN(__imp__sub_82969220);
REX_EXTERN(__imp__sub_82985088);
extern "C" REX_FUNC(sub_82969DE0) {
  NoteSubmit(base, ctx.r3.u32, ctx.r4.u32);
  if (BeyondCut(base, ctx.r3.u32))
    return;
  // fnxf_xiii_2_half_rate_dump: the parts of the level's pieces (224 bytes each at [node + 512], [node + 508] of them),
  // as floats, to find where a part keeps its bounds
  static std::atomic<int8_t> dump_parts_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool dump_parts = rex::OnceFlag(dump_parts_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_half_rate_dump)); });
  if (dump_parts && rex::latency::SwapCount() > 4000) {
    static std::atomic<uint32_t> lock{0};
    static uint32_t seen[24], count = 0;
    const uint32_t node = ctx.r3.u32;
    if (LoadF(base, node + 96) == 0.0f && LoadF(base, node + 104) == 0.0f && lock.exchange(1) == 0) {
      bool known = false;
      for (uint32_t i = 0; i < count; ++i)
        known = known || seen[i] == node;
      if (!known && count < 24) {
        seen[count++] = node;
        const uint32_t parts = Load(base, node + 508), at = Load(base, node + 512);
        REXLOG_INFO("[halfrate] parts of node {:08X}: {} at {:08X}; box ({:.0f} {:.0f} {:.0f})-({:.0f} {:.0f} {:.0f})", node,
                    parts, at, LoadF(base, node + 112), LoadF(base, node + 116), LoadF(base, node + 120),
                    LoadF(base, node + 128), LoadF(base, node + 132), LoadF(base, node + 136));
        for (uint32_t k = 0; k < parts && k < 5 && at >= 0x10000u; ++k) {
          std::string text;
          for (uint32_t o = 0; o < 224; o += 4) {
            const uint32_t w = Load(base, at + k * 224 + o);
            const float f = std::bit_cast<float>(w);
            if (w != 0 && std::isfinite(f) && std::fabs(f) > 0.01f && std::fabs(f) < 5000.0f)
              text += fmt::format(" +{}:{:.1f}", o, f);
            else if (w >= 0x40000000u && w < 0xC0000000u && (w & 3) == 0)
              text += fmt::format(" +{}:p", o);
          }
          REXLOG_INFO("[halfrate]   part {}:{}", k, text);
        }
      }
      lock.store(0);
    }
  }
  __imp__sub_82969DE0(ctx, base);
}
extern "C" REX_FUNC(sub_82969410) {
  NoteSubmit(base, ctx.r3.u32, ctx.r4.u32);
  if (BeyondCut(base, ctx.r3.u32))
    return;
  __imp__sub_82969410(ctx, base);
}
extern "C" REX_FUNC(sub_82969220) {
  NoteSubmit(base, ctx.r3.u32, ctx.r4.u32);
  if (BeyondCut(base, ctx.r3.u32))
    return;
  __imp__sub_82969220(ctx, base);
}
extern "C" REX_FUNC(sub_82985088) {
  if (std::bit_cast<float>(g_cut.load(std::memory_order_relaxed)) != 0.0f && BeyondCut(base, Load(base, ctx.r3.u32 + 4))) {
    g_items_skipped.fetch_add(1, std::memory_order_relaxed);
    return;
  }
  __imp__sub_82985088(ctx, base);
}

// sub_82985698(scene, node): the draw loop moves to another node's items: the node is drawn in this frame.
extern "C" REX_FUNC(sub_82985698) {
  static std::atomic<uint64_t> configured_once_{0};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const int configured = rex::OnceValue<int>(configured_once_, [&] { return REXCVAR_GET(fnxf_xiii_2_half_rate_objects); });
  if (configured == 1 || configured >= 3 || REXCVAR_GET(fnxf_xiii_2_half_rate_dump)) {
    const uint32_t node = ctx.r4.u32;
    if (node >= 0x10000u)
      if (Drawn *d = FindDrawn(node, true))
        d->frame.store(rex::latency::SwapCount(), std::memory_order_relaxed);
  }
  // fnxf_xiii_2_half_rate_dump: the first words of some nodes at the origin (the level's pieces) and of some with a place,
  // as floats, to find where a node keeps its bounds
  static std::atomic<int8_t> dump_nodes_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool dump_nodes = rex::OnceFlag(dump_nodes_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_half_rate_dump)); });
  if (dump_nodes && g_loop.load(std::memory_order_relaxed) == 0 && rex::latency::SwapCount() > 4000) {
    static uint32_t seen[40], count = 0, placed = 0;
    const uint32_t node = ctx.r4.u32;
    bool known = false;
    for (uint32_t i = 0; i < count; ++i)
      known = known || seen[i] == node;
    if (!known && count < 40 && node >= 0x10000u && node < 0xE0000000u) {
      const bool origin = LoadF(base, node + 96) == 0.0f && LoadF(base, node + 100) == 0.0f && LoadF(base, node + 104) == 0.0f;
      if (origin || placed < 4) {
        placed += !origin;
        seen[count++] = node;
        std::string text;
        for (uint32_t at = 0; at < 448; at += 4) {
          const uint32_t w = Load(base, node + at);
          const float f = std::bit_cast<float>(w);
          if (w != 0 && std::isfinite(f) && std::fabs(f) > 0.01f && std::fabs(f) < 5000.0f)
            text += fmt::format(" +{}:{:.1f}", at, f);
        }
        REXLOG_INFO("[halfrate] node {:08X} class {:08X} {}:{}", node, Load(base, node), origin ? "origin" : "placed", text);
      }
    }
  }
  if (configured != 0 && g_camera_known.load(std::memory_order_relaxed)) {
    // a census for the report: the nodes each of the frame's loops draws, by distance from the camera
    const uint32_t node = ctx.r4.u32;
    if (node >= 0x10000u && node < 0xE0000000u) {
      const float x = LoadF(base, node + 96), y = LoadF(base, node + 100), z = LoadF(base, node + 104);
      uint32_t bucket = 5;  // at the origin
      if (x != 0.0f || y != 0.0f || z != 0.0f) {
        const float dx = x - std::bit_cast<float>(g_camera[0].load(std::memory_order_relaxed));
        const float dy = y - std::bit_cast<float>(g_camera[1].load(std::memory_order_relaxed));
        const float dz = z - std::bit_cast<float>(g_camera[2].load(std::memory_order_relaxed));
        const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
        bucket = d < 15 ? 0 : d < 30 ? 1 : d < 60 ? 2 : d < 120 ? 3 : 4;
      }
      g_nodes[std::min(g_loop.load(std::memory_order_relaxed), 3u)][bucket].fetch_add(1, std::memory_order_relaxed);
    }
  }
  __imp__sub_82985698(ctx, base);
}

// sub_82985780(scene): the scene's draw loop. Here: the report, and the dumps that look for the camera.
extern "C" REX_FUNC(sub_82985780) {
  static const bool log = REXCVAR_GET(log_diagnostics) &&
                          (REXCVAR_GET(fnxf_xiii_2_half_rate_objects) != 0 || REXCVAR_GET(fnxf_xiii_2_half_rate_physics));
  static std::atomic<int8_t> dump_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool dump = rex::OnceFlag(dump_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_half_rate_dump)); });
  static uint64_t last_frame = 0, loops = 0, dumps = 0;
  const uint32_t scene = ctx.r3.u32;
  const uint64_t frame = rex::latency::SwapCount();
  const bool first_loop = frame != last_frame;
  last_frame = frame;
  static uint32_t loop_in_frame = 0;
  loop_in_frame = first_loop ? 0 : loop_in_frame + 1;
  g_loop.store(loop_in_frame, std::memory_order_relaxed);
  static std::atomic<int8_t> diag_loops_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool diag_loops = rex::OnceFlag(diag_loops_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_diag_loops)); });
  g_diag_loops = diag_loops;
  if (diag_loops) {
    static uint64_t frames = 0;
    if (first_loop) {  // the frame before is whole: compare each of its loops with the one before
      // (the shadow pass runs before the frame's first draw loop: its sums are this frame's)
      ++g_shadow.frames;
      g_shadow.same_placed += g_shadow.hash_placed == g_shadow.last_placed;
      g_shadow.same_static += g_shadow.hash_static == g_shadow.last_static;
      g_shadow.last_placed = g_shadow.hash_placed;
      g_shadow.last_static = g_shadow.hash_static;
      g_shadow.sum_queries += g_shadow.queries;
      g_shadow.sum_placed += g_shadow.placed;
      g_shadow.sum_statics += g_shadow.statics;
      g_shadow.queries = g_shadow.placed = g_shadow.statics = g_shadow.hash_placed = g_shadow.hash_static = 0;
      for (uint32_t l = 0; l < 8; ++l) {
        if (g_loop_hash[l] == 0 && g_loop_view[l] == 0)
          continue;
        ++g_loop_frames[l];
        g_loop_same[l] += g_loop_hash[l] == g_loop_last[l];
        g_loop_view_same[l] += g_loop_view[l] == g_loop_view_last[l];
        g_loop_last[l] = g_loop_hash[l];
        g_loop_view_last[l] = g_loop_view[l];
        g_loop_hash[l] = g_loop_view[l] = 0;
      }
      if ((++frames % 256) == 0) {
        std::string text;
        for (uint32_t l = 0; l < 8; ++l)
          if (g_loop_frames[l]) {
            text += fmt::format(" | loop {}: scene {:08X}, {:.1f} items a frame, the same items and matrices as the frame "
                                "before in {:.0f} % of the frames, the same view matrix in {:.0f} %; {:.1f} draws a frame",
                                l, g_loop_scene[l], double(g_loop_items[l]) / double(g_loop_frames[l]),
                                100.0 * double(g_loop_same[l]) / double(g_loop_frames[l]),
                                100.0 * double(g_loop_view_same[l]) / double(g_loop_frames[l]),
                                double(g_loop_draws[l]) / double(g_loop_frames[l]));
            g_loop_items[l] = g_loop_same[l] = g_loop_frames[l] = g_loop_view_same[l] = g_loop_draws[l] = 0;
          }
        REXLOG_INFO("[loops] {:.1f} draws a frame in all; {:.1f} in the job sub_829158B0, {:.1f} in sub_829151C0{}",
                    double(g_fnxf_xiii_2_draws_queued - g_frame_draws_at) / 256.0, double(g_job_draws[0]) / 256.0,
                    double(g_job_draws[1]) / 256.0, text);
        g_job_draws[0] = g_job_draws[1] = 0;
        REXLOG_INFO("[loops]   the shadow pass a frame: {:.1f} caster queries, {:.1f} of the level's pieces (the same "
                    "nodes and matrices as the frame before in {:.0f} % of the frames), {:.1f} placed nodes (the same in "
                    "{:.0f} %)",
                    double(g_shadow.sum_queries) / double(g_shadow.frames), double(g_shadow.sum_statics) / double(g_shadow.frames),
                    100.0 * double(g_shadow.same_static) / double(g_shadow.frames),
                    double(g_shadow.sum_placed) / double(g_shadow.frames),
                    100.0 * double(g_shadow.same_placed) / double(g_shadow.frames));
        g_shadow.frames = g_shadow.same_placed = g_shadow.same_static = 0;
        g_shadow.sum_queries = g_shadow.sum_placed = g_shadow.sum_statics = 0;
        for (ListCount &l : g_lists)
          if (l.list) {
            REXLOG_INFO("[loops]   submits to list {:08X} a frame: placed nodes {:.1f} under 15 m, {:.1f} to 30 m, {:.1f} to "
                        "60 m, {:.1f} beyond; the level's pieces {:.1f}",
                        l.list, double(l.placed[0]) / 256.0, double(l.placed[1]) / 256.0, double(l.placed[2]) / 256.0,
                        double(l.placed[3]) / 256.0, double(l.statics) / 256.0);
            l = ListCount{l.list};
          }
        g_frame_draws_at = g_fnxf_xiii_2_draws_queued;
      }
    }
    const uint32_t l = std::min(loop_in_frame, 7u);
    g_loop_scene[l] = scene;
    g_loop_draws_at = g_fnxf_xiii_2_draws_queued;
    uint64_t v = 0x1234567ull + scene;
    for (uint32_t at = 64; at < 128; at += 8) {
      uint64_t w;
      std::memcpy(&w, base + scene + at, 8);
      v = (v ^ w) * 0x9E3779B97F4A7C15ull;
    }
    g_loop_view[l] = v | 1;
  }
  t_is_main = true;
  if (first_loop) {
    fnxf_xiii_2::core0::NoteMainThread();  // cpu/fnxf_xiii_2_core0.cpp
    MeasureMainThread();
  }
  if (first_loop) {
    // The frame's first loop is the main scene's. scene + 64: its view matrix (rows; the translation in row 3):
    // view = world * R + t, so the camera is at -t * transpose(R).
    float m[16];
    for (uint32_t i = 0; i < 16; ++i)
      m[i] = LoadF(base, scene + 64 + i * 4);
    bool finite = true;
    for (float v : m)
      finite = finite && std::isfinite(v);
    if (finite) {
      for (uint32_t j = 0; j < 3; ++j) {
        const float c = -(m[12] * m[j * 4 + 0] + m[13] * m[j * 4 + 1] + m[14] * m[j * 4 + 2]);
        g_camera[j].store(std::bit_cast<uint32_t>(c), std::memory_order_relaxed);
      }
      g_camera_known.store(true, std::memory_order_relaxed);
    }
  }
  if (first_loop && (log || dump) && (++loops % 256) == 0) {
    if (log)
      REXLOG_INFO("[halfrate] {} job calls, {} left out ({} for undrawn objects, {} for far or logic-only ones, {} of these logic-only), {} physics stages left out; A/B off {}; camera "
                  "{:.1f} {:.1f} {:.1f}; main thread {:.1f} ms of CPU a frame, slow {}; draw cut-off {:.0f} m, {:.1f} items of "
                  "placed nodes and {:.1f} of the level's pieces a frame left out (nodes at the submit, items after it; {:.1f} "
                  "at the item insert, {:.1f} shadow casters); {:.1f} level animation jobs a frame frozen",
                  g_calls.exchange(0), g_skipped.exchange(0), g_undrawn.exchange(0), g_far.exchange(0), g_logic.exchange(0), g_physics_skipped.exchange(0),
                  g_fnxf_xiii_2_half_rate_ab_off.load(), std::bit_cast<float>(g_camera[0].load()),
                  std::bit_cast<float>(g_camera[1].load()), std::bit_cast<float>(g_camera[2].load()),
                  double(g_cpu_us.load()) / 1000.0, g_slow.load(), std::bit_cast<float>(g_cut.load()),
                  double(g_draws_skipped.exchange(0)) / 256.0, double(g_statics_skipped.exchange(0)) / 256.0,
                  double(g_items_skipped.exchange(0)) / 256.0, double(g_shadows_skipped.exchange(0)) / 256.0,
                  double(g_frozen.exchange(0)) / 256.0);
    if (log) {
      std::string text;
      for (uint32_t l = 0; l < 4; ++l) {
        text += fmt::format(" loop {}:", l);
        for (uint32_t b = 0; b < 6; ++b)
          text += fmt::format(" {:.1f}", double(g_nodes[l][b].exchange(0)) / 256.0);
      }
      REXLOG_INFO("[halfrate] nodes drawn a frame by distance (under 15 m, 30, 60, 120, beyond, at the origin):{}", text);
    }
    if (dump && loops >= 3840 && dumps < 1) {
      ++dumps;
      const uint32_t context = Load(base, scene);
      REXLOG_INFO("[halfrate] dump {}: frame {} scene {:08X} context {:08X}", dumps, frame, scene, context);
      // the r3 of each job kind (sorted, the lowest 14): the thunk adds an adjustment to the object's pointer
      for (uint32_t kind = 0; kind < 4; ++kind) {
        std::vector<uint32_t> keys;
        for (uint32_t i = 0; i < kSlots; ++i) {
          const uint32_t key = g_pending[i].key.load(std::memory_order_relaxed);
          if (key && (key & 3) == kind)
            keys.push_back(key & ~3u);
        }
        std::sort(keys.begin(), keys.end());
        std::string text;
        for (size_t i = 0; i < keys.size() && i < 14; ++i)
          text += fmt::format("{:08X} ", keys[i]);
        REXLOG_INFO("[halfrate]   kind {}: {} keys: {}", kind, keys.size(), text);
      }
      uint32_t shown = 0;
      for (uint32_t i = 0; i < kSlots && shown < 40; ++i) {
        const uint32_t key = g_pending[i].key.load(std::memory_order_relaxed);
        if (!key || (key & 3) != 1)
          continue;
        const uint32_t object = key & ~3u;
        const Info *info = FindInfo(object);
        const uint32_t with_node = info ? info->with_node.load() : 0;
        if (!with_node)
          continue;
        const uint32_t node = Load(base, with_node + 184);
        if (node < 0x10000u || node >= 0xE0000000u)
          continue;
        const Drawn *d = FindDrawn(node, false);
        REXLOG_INFO("[halfrate]   obj {:08X} cls {:08X} node {:08X} drawn {} +96 ({:.1f} {:.1f} {:.1f}) +400 ({:.1f} {:.1f} {:.1f})",
                    object, Load(base, object), node, d && d->frame.load() + 2 >= frame ? 1 : 0, LoadF(base, node + 96),
                    LoadF(base, node + 100), LoadF(base, node + 104), LoadF(base, node + 400), LoadF(base, node + 404),
                    LoadF(base, node + 408));
        ++shown;
      }
      for (uint32_t block : {scene, context}) {
        const uint32_t size = block == scene ? 512u : 0u;
        for (uint32_t at = 0; at < size; at += 64) {
          std::string text;
          for (uint32_t k = 0; k < 64; k += 4)
            text += fmt::format("{:08X} ", Load(base, block + at + k));
          REXLOG_INFO("[halfrate]   {} +{:5}: {}", block == scene ? "scene" : "context", at, text);
        }
      }
    }
  }
  __imp__sub_82985780(ctx, base);
  if (g_diag_loops)
    g_loop_draws[std::min(g_loop.load(std::memory_order_relaxed), 7u)] += g_fnxf_xiii_2_draws_queued - g_loop_draws_at;
}

// fnxf_xiii_2_diag_loops: the draws the two main-thread jobs around the draw loops queue (sub_829158B0 runs just before
// the scene submission sub_829151C0 and uses the D3D device).
REX_EXTERN(__imp__sub_829158B0);
REX_EXTERN(__imp__sub_829151C0);
extern "C" REX_FUNC(sub_829158B0) {
  const uint64_t at = g_fnxf_xiii_2_draws_queued;
  __imp__sub_829158B0(ctx, base);
  g_job_draws[0] += g_fnxf_xiii_2_draws_queued - at;
}
extern "C" REX_FUNC(sub_829151C0) {
  const uint64_t at = g_fnxf_xiii_2_draws_queued;
  __imp__sub_829151C0(ctx, base);
  g_job_draws[1] += g_fnxf_xiii_2_draws_queued - at;
}

// fnxf_xiii_2_diag_loops: who reaches the effect threads' barrier sub_82BE0698 on the main thread (the guest return
// addresses up the stack: the back chain at [r1], a function's saved lr at [its caller's r1 - 8]), each distinct
// chain logged once, and the time the main thread spends inside per chain's first two callers.
REX_EXTERN(__imp__sub_82BE0698);
extern "C" REX_FUNC(sub_82BE0698) {
  // (g_diag_loops, not the cvar: the effect threads call this before the config is read)
  static std::atomic<uint32_t> lock{0};
  if (!g_diag_loops || lock.exchange(1) != 0) {
    __imp__sub_82BE0698(ctx, base);
    return;
  }
  uint32_t chain[10] = {uint32_t(ctx.lr)};
  uint32_t n = 1, sp = ctx.r1.u32;
  for (; n < 10; ++n) {
    const uint32_t prev = Load(base, sp);
    if (prev <= sp || prev - sp > 0x10000u)
      break;
    chain[n] = Load(base, prev - 8);
    sp = prev;
  }
  static uint64_t seen[16];
  static uint32_t count = 0;
  uint64_t h = 0;
  for (uint32_t i = 0; i < n; ++i)
    h = (h ^ chain[i]) * 0x9E3779B97F4A7C15ull;
  bool known = false;
  for (uint32_t i = 0; i < count; ++i)
    known = known || seen[i] == h;
  if (!known && count < 16) {
    seen[count++] = h;
    std::string text;
    for (uint32_t i = 0; i < n; ++i)
      text += fmt::format(" {:08X}", chain[i]);
    REXLOG_INFO("[loops] effect barrier reached (main thread: {}) through:{}", t_is_main, text);
  }
  lock.store(0);
  __imp__sub_82BE0698(ctx, base);
}

#endif  // __aarch64__
