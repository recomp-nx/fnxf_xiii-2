// fnxf_xiii_2 (2026-11-18, fnxf_xiii_2_diag_rw_jobs; needs a build with app/rw_log_on.txt): a measurement, no change in
// behaviour. Could one of the jobs the game runs on the main thread only (sub_829158B0, sub_8290F4C0, sub_8290F510;
// the scene submission sub_829151C0 for comparison) run on another core while the main thread goes on? With
// REX_RW_LOG the generated code reports every guest load and store (tools/rw_log_pch.py). One frame in 120 this file
// cuts the main thread's work into segments (each of the four jobs, and the stretches between them, from the first
// of the jobs in a frame to the first in the next frame) and keeps, per 64-byte line, which segments read it and
// which wrote it (the main thread's stack left out). The [rwjobs] report: per job and other segment, the lines
//   - the job writes and the other reads or writes (the other would see the job's result or not: order matters),
//   - the job reads and the other writes,
// by region. A job with none of these against the segments that would run beside it could run at the same time, as
// far as guest memory goes (host-side calls, kernel objects and the worker threads are not seen here).
// Takes the place of fnxf_xiii_2_rw_log.cpp (the same three entry points): only one of the two is built.
#include <rex/cvar.h>
#include <rex/frame_latency.h>
#include <rex/hook.h>
#include <rex/logging.h>

#include <fmt/format.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_diag_rw_jobs, false, "fnxf_xiii_2",
                    "Diagnostic (needs a build with app/rw_log_on.txt): the memory the main thread's own jobs share "
                    "with the rest of its frame, a [rwjobs] report for one frame in 120. Slow")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

extern "C" {
unsigned char g_rex_rw_log = 0;
}

#if defined(__aarch64__)

REX_EXTERN(__imp__sub_829158B0);
REX_EXTERN(__imp__sub_8290F4C0);
REX_EXTERN(__imp__sub_8290F510);
REX_EXTERN(__imp__sub_829151C0);

namespace {
constexpr uint32_t kSlots = 1u << 21;
constexpr uint32_t kMaxSegments = 16;
struct Line {
  uint32_t line = 0;  // ea >> 6, + 1 (0 = free)
  uint16_t read = 0, written = 0;  // a bit per segment
};
Line *g_lines = nullptr;
struct Segment {
  uint32_t job = 0;  // the job's function, 0 = the stretch after the segment before
  uint64_t reads = 0, writes = 0;
};
std::vector<Segment> g_segments;
thread_local bool t_logging = false;
bool g_active = false;
uint32_t g_depth = 0, g_stack_lo = 0, g_stack_hi = 0;
uint64_t g_start_frame = 0, g_last_logged = 0, g_overflow = 0;

inline Line *Find(uint32_t line) {
  uint32_t i = (line * 2654435761u) >> 11;
  for (uint32_t probe = 0; probe < 128; ++probe, i = (i + 1) & (kSlots - 1)) {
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

void Access(uint32_t ea, bool write) {
  if (!t_logging || (ea >= g_stack_lo && ea < g_stack_hi) || g_segments.empty())
    return;
  const uint32_t segment = uint32_t(g_segments.size()) - 1;
  Segment &s = g_segments.back();
  ++(write ? s.writes : s.reads);
  if (Line *l = Find(ea >> 6))
    (write ? l->written : l->read) |= uint16_t(1u << segment);
}

int Region(uint32_t ea, uint32_t device) {
  if (ea >= device && ea < device + 0x4000) return 0;
  if (ea >= 0x82E9A000u && ea < 0x82EC0000u) return 1;
  if (ea >= 0x82000000u && ea < 0x83000000u) return 2;
  return 3;
}

std::string Name(const Segment &s, uint32_t index) {
  return s.job ? fmt::format("{} job {:08X}", index, s.job) : fmt::format("{} (after {})", index, index - 1);
}

void Report(const uint8_t *base) {
  const uint32_t device = __builtin_bswap32(*reinterpret_cast<const uint32_t *>(base + 0x82E9A420u));
  const uint32_t n = uint32_t(g_segments.size());
  struct Pair {
    uint32_t write_read[4] = {}, write_write[4] = {}, read_write[4] = {};
    uint32_t examples[3][5] = {};
    uint32_t shown[3] = {};
  };
  std::vector<Pair> pairs(size_t(n) * n);
  std::vector<uint32_t> lines_read(n), lines_written(n);
  uint32_t lines = 0;
  for (uint32_t i = 0; i < kSlots; ++i) {
    const Line &l = g_lines[i];
    if (!l.line)
      continue;
    ++lines;
    const uint32_t ea = (l.line - 1) << 6;
    const int region = Region(ea, device);
    for (uint32_t x = 0; x < n; ++x) {
      const bool xr = (l.read >> x) & 1, xw = (l.written >> x) & 1;
      lines_read[x] += xr;
      lines_written[x] += xw;
      if (!g_segments[x].job || (!xr && !xw))
        continue;
      for (uint32_t s = 0; s < n; ++s) {
        if (s == x)
          continue;
        const bool sr = (l.read >> s) & 1, sw = (l.written >> s) & 1;
        Pair &p = pairs[size_t(x) * n + s];
        const bool kinds[3] = {xw && sr, xw && sw, xr && sw && !xw};
        uint32_t *counts[3] = {p.write_read, p.write_write, p.read_write};
        for (int k = 0; k < 3; ++k)
          if (kinds[k]) {
            ++counts[k][region];
            if (p.shown[k] < 5)
              p.examples[k][p.shown[k]++] = ea;
          }
      }
    }
  }
  std::string order;
  for (uint32_t i = 0; i < n; ++i)
    order += fmt::format("[{}: {} loads {} stores, {} lines read {} written] ", Name(g_segments[i], i),
                         g_segments[i].reads, g_segments[i].writes, lines_read[i], lines_written[i]);
  REXLOG_INFO("[rwjobs] frame {}: {} lines touched outside the stack, device {:08X}{}; segments in order: {}",
              g_start_frame, lines, device, g_overflow ? " (TABLE FULL)" : "", order);
  const auto four = [](const uint32_t *c) {
    return fmt::format("{} (device {}, state caches {}, other globals {}, heap {})", c[0] + c[1] + c[2] + c[3], c[0], c[1],
                       c[2], c[3]);
  };
  const auto examples = [](const Pair &p, int k) {
    std::string t;
    for (uint32_t i = 0; i < p.shown[k]; ++i)
      t += fmt::format(" {:08X}", p.examples[k][i]);
    return t;
  };
  for (uint32_t x = 0; x < n; ++x) {
    if (!g_segments[x].job)
      continue;
    for (uint32_t s = 0; s < n; ++s) {
      if (s == x)
        continue;
      const Pair &p = pairs[size_t(x) * n + s];
      REXLOG_INFO("[rwjobs]   {} against {}: it writes what the other reads: {} |{}; both write: {} |{}; it reads what "
                  "the other writes: {} |{}",
                  Name(g_segments[x], x), Name(g_segments[s], s), four(p.write_read), examples(p, 0),
                  four(p.write_write), examples(p, 1), four(p.read_write), examples(p, 2));
    }
  }
}

void Job(PPCContext &ctx, uint8_t *base, uint32_t job, void (*original)(PPCContext &, uint8_t *)) {
  static const bool on = REXCVAR_GET(fnxf_xiii_2_diag_rw_jobs);
  if (!on) {
    original(ctx, base);
    return;
  }
  if (g_depth == 0) {
    const uint64_t frame = rex::latency::SwapCount();
    if (g_active && frame != g_start_frame && t_logging) {  // the next frame's first job: the logged frame is whole
      g_rex_rw_log = 0;
      t_logging = false;
      g_active = false;
      Report(base);
    }
    if (!g_active && frame >= g_last_logged + 120) {
      g_last_logged = frame;
      g_start_frame = frame;
      if (!g_lines)
        g_lines = new Line[kSlots]();
      else
        std::memset(static_cast<void *>(g_lines), 0, sizeof(Line) * kSlots);
      g_segments.clear();
      g_overflow = 0;
      g_stack_hi = ctx.r1.u32 + 0x10000;
      g_stack_lo = ctx.r1.u32 - 0x100000;
      g_active = true;
      t_logging = true;
      g_rex_rw_log = 1;
    }
    if (g_active && t_logging && g_segments.size() < kMaxSegments)
      g_segments.push_back(Segment{job});
  }
  ++g_depth;
  original(ctx, base);
  --g_depth;
  if (g_depth == 0 && g_active && t_logging && g_segments.size() < kMaxSegments)
    g_segments.push_back(Segment{0});
}
}  // namespace

extern "C" void RexRwLogRead(unsigned ea) noexcept { Access(ea, false); }
extern "C" void RexRwLogWrite(unsigned ea) noexcept { Access(ea, true); }
extern "C" void RexRwLogWriteHost(const void *host, const unsigned char *base) noexcept {
  Access(uint32_t(static_cast<const unsigned char *>(host) - base), true);
}

extern "C" REX_FUNC(sub_829158B0) { Job(ctx, base, 0x829158B0u, __imp__sub_829158B0); }
extern "C" REX_FUNC(sub_8290F4C0) { Job(ctx, base, 0x8290F4C0u, __imp__sub_8290F4C0); }
extern "C" REX_FUNC(sub_8290F510) { Job(ctx, base, 0x8290F510u, __imp__sub_8290F510); }
extern "C" REX_FUNC(sub_829151C0) { Job(ctx, base, 0x829151C0u, __imp__sub_829151C0); }

#endif  // __aarch64__
