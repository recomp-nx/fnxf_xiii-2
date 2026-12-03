// fnxf_xiii_2 (2026-11-18, fnxf_xiii_2_diag_rw_log; needs a build with app/rw_log_on.txt): a measurement, no change in
// behaviour. Can two objects of the scene's draw loop be submitted at the same time? The loop sub_82985780(scene)
// walks its sorted items and calls sub_82985698(scene, node) whenever the node (the object) of the item changes: one
// "iteration" here is everything from one such call to the next. With REX_RW_LOG the generated code reports every
// guest load and store (tools/rw_log_pch.py); this file keeps, per 64-byte line, the iteration that wrote it last,
// and counts
//   - a read of a line an EARLIER iteration of the same loop wrote (the later one depends on the earlier), and
//   - a write of a line an earlier iteration wrote (both write the same place: a state cache, a counter, an allocator),
// leaving out the main thread's stack. One frame in 60 is logged (the logging is slow). A [rwlog] report per logged
// frame and loop: the iterations, how many depend on an earlier one, and the lines they share, with what is known
// about each (the scene object, its context [scene+0], or the plain address).
#include <rex/cvar.h>
#include <rex/frame_latency.h>
#include <rex/hook.h>
#include <rex/logging.h>

#include <fmt/format.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_diag_rw_log, false, "fnxf_xiii_2",
                    "Diagnostic (needs a build with app/rw_log_on.txt): the memory the scene's draw-loop iterations "
                    "share, a [rwlog] report for one frame in 60. Slow")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

extern "C" {
unsigned char g_rex_rw_log = 0;
}

#if defined(__aarch64__)

REX_EXTERN(__imp__sub_82985780);
REX_EXTERN(__imp__sub_82985698);

namespace {
constexpr uint32_t kSlots = 1u << 19;
struct Line {
  uint32_t line = 0;      // ea >> 6, + 1 (0 = free)
  uint16_t epoch = 0;     // the loop it belongs to
  uint16_t writer = 0;    // iteration + 1 that wrote it last in this loop (0 = none)
};
Line *g_lines = nullptr;
struct Shared {
  uint32_t reads = 0, writes = 0;
  uint16_t first_writer = 0, first_other = 0;
};
thread_local bool t_logging = false;
uint16_t g_epoch = 0, g_iteration = 0;
uint32_t g_stack_lo = 0, g_stack_hi = 0, g_scene = 0, g_context = 0;
uint64_t g_reads = 0, g_writes = 0, g_overflow = 0;
std::unordered_map<uint32_t, Shared> g_shared;
std::vector<uint8_t> g_dependent;  // per iteration: depends on an earlier one (1 a read, 2 a write)

inline Line *Find(uint32_t line) {
  uint32_t i = (line * 2654435761u) >> 13;
  for (uint32_t probe = 0; probe < 64; ++probe, i = (i + 1) & (kSlots - 1)) {
    Line &l = g_lines[i];
    if (l.line == line + 1)
      return &l;
    if (l.line == 0) {
      l.line = line + 1;
      return &l;
    }
  }
  ++g_overflow;
  return nullptr;
}
inline bool Stack(uint32_t ea) { return ea >= g_stack_lo && ea < g_stack_hi; }

void Access(uint32_t ea, bool write) {
  if (!t_logging || Stack(ea) || g_iteration == 0)
    return;
  ++(write ? g_writes : g_reads);
  Line *l = Find(ea >> 6);
  if (!l)
    return;
  if (l->epoch != g_epoch) {
    l->epoch = g_epoch;
    l->writer = 0;
  }
  if (l->writer && l->writer != g_iteration) {
    Shared &s = g_shared[ea >> 6];
    if (!s.first_writer) {
      s.first_writer = l->writer;
      s.first_other = g_iteration;
    }
    ++(write ? s.writes : s.reads);
    if (g_iteration < g_dependent.size())
      g_dependent[g_iteration] |= write ? 2 : 1;
  }
  if (write)
    l->writer = g_iteration;
}

std::string Where(uint32_t ea) {
  if (ea >= g_scene && ea < g_scene + 4096)
    return fmt::format("scene+{}", ea - g_scene);
  if (ea >= g_context && ea < g_context + 16384)
    return fmt::format("context+{}", ea - g_context);
  return fmt::format("{:08X}", ea);
}

uint64_t g_last_logged_frame = 0;
uint32_t g_loop_in_frame = 0;
uint64_t g_loop_frame = 0;
}  // namespace

extern "C" void RexRwLogRead(unsigned ea) noexcept { Access(ea, false); }
extern "C" void RexRwLogWrite(unsigned ea) noexcept { Access(ea, true); }
extern "C" void RexRwLogWriteHost(const void *host, const unsigned char *base) noexcept {
  Access(uint32_t(static_cast<const unsigned char *>(host) - base), true);
}

// sub_82985698(scene, node): the loop's item belongs to another node.
extern "C" REX_FUNC(sub_82985698) {
  if (t_logging) {
    if (g_iteration < 0xFFFE)
      ++g_iteration;
    if (g_dependent.size() <= g_iteration)
      g_dependent.resize(size_t(g_iteration) + 64, 0);
  }
  __imp__sub_82985698(ctx, base);
}

extern "C" REX_FUNC(sub_82985780) {
  static const bool on = REXCVAR_GET(fnxf_xiii_2_diag_rw_log);
  if (!on) {
    __imp__sub_82985780(ctx, base);
    return;
  }
  const uint64_t frame = rex::latency::SwapCount();
  if (frame != g_loop_frame) {
    g_loop_frame = frame;
    g_loop_in_frame = 0;
  }
  const uint32_t loop = g_loop_in_frame++;
  // one frame in 60, every loop of it
  const bool log = frame >= g_last_logged_frame + 60 || frame == g_last_logged_frame;
  if (!log) {
    __imp__sub_82985780(ctx, base);
    return;
  }
  g_last_logged_frame = frame;
  if (!g_lines)
    g_lines = new Line[kSlots]();
  if (++g_epoch == 0) {  // wrapped: forget every line
    std::memset(static_cast<void *>(g_lines), 0, sizeof(Line) * kSlots);
    g_epoch = 1;
  }
  g_iteration = 0;
  g_shared.clear();
  g_dependent.assign(256, 0);
  g_reads = g_writes = 0;
  g_scene = ctx.r3.u32;
  g_context = __builtin_bswap32(*reinterpret_cast<const uint32_t *>(base + g_scene));
  g_stack_hi = ctx.r1.u32 + 0x2000;
  g_stack_lo = ctx.r1.u32 - 0x100000;
  t_logging = true;
  g_rex_rw_log = 1;
  __imp__sub_82985780(ctx, base);
  g_rex_rw_log = 0;
  t_logging = false;

  uint32_t on_read = 0, on_write_only = 0;
  for (uint32_t i = 1; i <= g_iteration && i < g_dependent.size(); ++i) {
    on_read += (g_dependent[i] & 1) != 0;
    on_write_only += g_dependent[i] == 2;
  }
  std::vector<std::pair<uint32_t, Shared>> rows(g_shared.begin(), g_shared.end());
  std::sort(rows.begin(), rows.end(),
            [](const auto &a, const auto &b) { return a.second.reads + a.second.writes > b.second.reads + b.second.writes; });
  uint32_t in_scene = 0, in_context = 0, elsewhere = 0;
  for (const auto &[line, s] : rows) {
    const uint32_t ea = line << 6;
    if (ea >= g_scene && ea < g_scene + 4096)
      ++in_scene;
    else if (ea >= g_context && ea < g_context + 16384)
      ++in_context;
    else
      ++elsewhere;
  }
  REXLOG_INFO("[rwlog] frame {} loop {}: {} iterations (nodes), {} loads and {} stores outside the stack; {} iterations "
              "read what an earlier one wrote, {} more only write where an earlier one wrote; {} shared 64-byte lines "
              "({} in the scene object, {} in its context, {} elsewhere); scene {:08X} context {:08X}{}",
              frame, loop, g_iteration, g_reads, g_writes, on_read, on_write_only, rows.size(), in_scene, in_context,
              elsewhere, g_scene, g_context, g_overflow ? " (TABLE FULL)" : "");
  // By region: the D3D device ([0x82E9A420], 16 KB), the game's state caches beside that pointer (0x82E9A000-
  // 0x82EC0000), its other globals (the image, 0x82000000-0x83000000), the context, everything else (the heap).
  const uint32_t device = __builtin_bswap32(*reinterpret_cast<const uint32_t *>(base + 0x82E9A420u));
  struct Region { const char *name; uint32_t lines = 0; uint64_t reads = 0, writes = 0; } regions[5] = {
      {"D3D device"}, {"state caches 82E9A000-82EC0000"}, {"other globals"}, {"context"}, {"heap"}};
  std::string heap_text, global_text;
  uint32_t heap_shown = 0, global_shown = 0;
  for (const auto &[line, sh] : rows) {
    const uint32_t ea = line << 6;
    int r = 4;
    if (ea >= device && ea < device + 0x4000) r = 0;
    else if (ea >= 0x82E9A000u && ea < 0x82EC0000u) r = 1;
    else if (ea >= 0x82000000u && ea < 0x83000000u) r = 2;
    else if (ea >= g_context && ea < g_context + 16384) r = 3;
    ++regions[r].lines;
    regions[r].reads += sh.reads;
    regions[r].writes += sh.writes;
    if (r == 4 && heap_shown++ < 24)
      heap_text += fmt::format("{:08X} r{} w{} ({}->{}); ", ea, sh.reads, sh.writes, sh.first_writer, sh.first_other);
    if (r == 2 && global_shown++ < 16)
      global_text += fmt::format("{:08X} r{} w{}; ", ea, sh.reads, sh.writes);
  }
  std::string region_text;
  for (const Region &r : regions)
    region_text += fmt::format("{}: {} lines, {} reads, {} writes; ", r.name, r.lines, r.reads, r.writes);
  REXLOG_INFO("[rwlog]   by region (device {:08X}): {}", device, region_text);
  if (!heap_text.empty())
    REXLOG_INFO("[rwlog]   heap lines: {}", heap_text);
  if (!global_text.empty())
    REXLOG_INFO("[rwlog]   other globals: {}", global_text);
  std::string text;
  for (size_t i = 0; i < rows.size() && i < 40; ++i) {
    const Shared &s = rows[i].second;
    text += fmt::format("{} r{} w{} (first {}->{}); ", Where(rows[i].first << 6), s.reads, s.writes, s.first_writer,
                        s.first_other);
  }
  if (!text.empty())
    REXLOG_INFO("[rwlog]   shared lines, most used first (reads / writes after another iteration's write): {}", text);
}

#endif  // __aarch64__
