// fnxf_xiii_2 (2026-11-18): the game's occlusion queries, counted by the host GPU.
//
// FF XIII-2's D3D (XDK 2.0.20871) issues a query with D3DQuery_Issue (sub_828546A0: r3 the query, r4 the flags,
// 2 begin, 1 end) and reads it with D3DQuery_GetData (sub_82854950).
// An occlusion query is type 9 ([query +4]); its result memory is one 64-byte block per tile
// ([query +0x1C + 4i], physical addresses, i < [query +0x94]). At its end the 360 GPU first writes 0xFFFFFEED into each
// block's +0x10 and +0x14 (MEM_WRITE packets in the ring), then the sample counts of the ZPASS_DONE events; GetData
// checks the query's fence ([query +0x18]), then that those two words changed, and sums each block's little-endian
// words: (+0x10 + +0x14) - (+0x30 + +0x34) samples.
//
// The game's one user: sub_829B2108 draws one thing 16 times between a begin and an end (a value stepped 15, 31 ...
// 271: alpha-test thresholds, so a 16-bucket histogram of the picture), and a later frame reads the 16 results with
// GetData (sub_829B19D8: 16 bytes, flags 0, asked once a frame without waiting) and takes the differences once all 16
// are there. Renut draws with deko3d and executes none of the ring's packets, so the blocks were never written: the
// results never came and whatever they drive never moved.
//
// Here, at each begin and end, a deko3d samples-passed report is recorded into the render thread's stream between the
// same draws (the D3D draws reach it in order), into a query pool of the host GPU; at the end the blocks get the
// sentinel at once (as the GPU's MEM_WRITE would, before the counts), and once the GPU has written both reports
// (their timestamps are no longer 0), the samples that passed between them are written into the first block as the
// 360 GPU's sums would give them (every other word 0). GetData itself is the game's: it is only preceded by that check,
// so its fence check, its S_FALSE and its result are its own.
#include <rex/cvar.h>
#include <rex/once.h>  // fnxf_xiii_2 (2026-12-28, from mf2_nx)
#include <rex/hook.h>
#include <rex/logging.h>

#include <atomic>
#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include <fmt/format.h>

#include "renut_engine/gpu/backend/queued.h"
#include "renut_engine/gpu/backend/render_thread.h"
#include "renut_engine/gpu/backend/video.h"
#include "renut_engine/gpu/guest/guest_memory.h"
#include "renut_engine/gpu/log.h"
#include "renut_engine/gpu/fnxf_xiii_2_renut_select.h"
#include <rex/types.h>
#include <plume_deko3d.h>

REXCVAR_DECLARE(bool, log_diagnostics);
REXCVAR_DEFINE_BOOL(fnxf_xiii_2_occlusion_queries, true, "Game/Fixes",
                    "The game's occlusion queries (a 16-bucket histogram of the picture, sub_829B2108) counted by the "
                    "host GPU; off: their results never come, as before 2026-11-18")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(fnxf_xiii_2_diag_queries, false, "Game/Diagnostics",
                    "A log line per finished occlusion query (its samples), and the 16 results the game reads together "
                    "([queries] lines, 3000 at most)");

using namespace renut::gpu;

REX_EXTERN(__imp__sub_828546A0);  // D3DQuery_Issue(query, flags)
REX_EXTERN(__imp__sub_82854950);  // D3DQuery_GetData(query, data, size, flags)

namespace {
constexpr u32 kOcclusionQuery = 9;
constexpr u32 kIssueEnd = 1, kIssueBegin = 2;
constexpr u32 kSentinel = 0xFFFFFEEDu;
constexpr uint32_t kReports = 4096;  // a ring of the pool's reports

struct Pending {
  u32 query;
  std::vector<u32> blocks;  // the result blocks' virtual addresses
  int32_t begin, end;       // report indices (begin -1: none recorded)
  // fnxf_xiii_2 (2026-11-26): the renderer's own draws made while the query was open (report pairs), not the game's:
  // their samples are taken off its result (OcclusionQueriesExcludeBeginLocked).
  std::vector<std::pair<int32_t, int32_t>> excluded;
};

std::mutex g_mutex;                         // the pending list and the begin map
std::vector<Pending> g_pending;
std::unordered_map<u32, int32_t> g_begin;   // query -> its begin report (render thread)
std::unordered_map<u32, std::vector<std::pair<int32_t, int32_t>>> g_excluded;  // open query -> renderer draws in it
int32_t g_exclude_begin = -1;
std::unique_ptr<plume::RenderQueryPool> g_pool;  // render thread (created there)
const volatile uint64_t *g_reports = nullptr;
uint32_t g_next = 0;
std::atomic<uint32_t> g_diag_lines{0};

bool On() {
  static std::atomic<int8_t> on_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool on = rex::OnceFlag(on_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_occlusion_queries)); });
  return on && ::fnxf_xiii_2::renut_gpu::Active();
}

u32 Be32(u32 va) {
  const auto *p = GuestPtr<const be_u32>(va);
  return p ? u32(*p) : 0;
}

// A physical address as the 360's D3D turns it into a virtual one (GetData: 0xC0000000 + the address, plus 4 KB
// from 0x1FE00000 up).
u32 BlockVa(u32 phys) { return 0xC0000000u + (phys & 0x1FFFFFFFu) + (((phys >> 20) + 0x200u) & 0x1000u); }

std::vector<u32> Blocks(u32 query) {
  std::vector<u32> out;
  const u32 tiles = Be32(query + 0x94);
  for (u32 i = 0; i < tiles && i < 16; i++)
    if (const u32 phys = Be32(query + 0x1C + i * 4))
      out.push_back(BlockVa(phys));
  return out;
}

// Render thread, State().mutex held: a samples-passed report into the next slot of the ring.
int32_t ReportLocked() {
  plume::RenderCommandList *cmd = Video::CommandListLocked();
  if (!cmd && Video::EnsureCommandListLocked())
    cmd = Video::CommandListLocked();
  if (!cmd)
    return -1;
  if (!g_pool) {
    if (plume::RenderDevice *device = Video::Device())
      g_pool = device->createQueryPool(kReports);
    g_reports = g_pool ? plume::Deko3DQueryReports(g_pool.get()) : nullptr;
    if (!g_reports) {
      RGPU_ERROR("[queries] no query pool for the occlusion queries");
      g_pool.reset();
      return -1;
    }
  }
  const uint32_t index = g_next;
  g_next = (g_next + 1) % kReports;
  const_cast<volatile uint64_t *>(g_reports)[index * 2] = 0;
  const_cast<volatile uint64_t *>(g_reports)[index * 2 + 1] = 0;  // the timestamp: 0 until the GPU writes it
  cmd->writeSamplesPassed(g_pool.get(), index);
  return int32_t(index);
}

bool Written(int32_t index) { return index >= 0 && g_reports && g_reports[uint32_t(index) * 2 + 1] != 0; }

// The finished queries' results into their blocks (any thread).
void Resolve() {
  std::lock_guard lock(g_mutex);
  for (size_t i = 0; i < g_pending.size();) {
    Pending &p = g_pending[i];
    bool excluded_written = true;
    for (const auto &[a, b] : p.excluded)
      excluded_written = excluded_written && Written(a) && Written(b);
    if (p.end < 0 || !Written(p.end) || (p.begin >= 0 && !Written(p.begin)) || !excluded_written) {
      ++i;
      continue;
    }
    const uint64_t end = g_reports[uint32_t(p.end) * 2];
    const uint64_t begin = p.begin >= 0 ? g_reports[uint32_t(p.begin) * 2] : end;
    uint64_t own = 0;
    for (const auto &[a, b] : p.excluded) {
      const uint64_t ra = g_reports[uint32_t(a) * 2], rb = g_reports[uint32_t(b) * 2];
      own += rb >= ra ? rb - ra : 0;
    }
    const uint64_t game = end >= begin ? end - begin : 0;
    const uint32_t samples = uint32_t(std::min<uint64_t>(game >= own ? game - own : 0, 0xFFFFFFFFu));
    for (size_t b = 0; b < p.blocks.size(); b++) {
      if (u8 *block = GuestPtr<u8>(p.blocks[b])) {
        std::memset(block, 0, 0x40);
        if (b == 0)
          std::memcpy(block + 0x10, &samples, 4);  // little-endian, as GetData reads it
      }
    }
    if (REXCVAR_GET(fnxf_xiii_2_diag_queries) && g_diag_lines.fetch_add(1) < 24000)
      RGPU_INFO("[queries] {:08X}: {} samples ({} blocks; reports {} {})", p.query, samples, p.blocks.size(), p.begin,
                p.end);
    p = std::move(g_pending.back());
    g_pending.pop_back();
  }
}
}  // namespace

extern "C" REX_FUNC(sub_828546A0) {
  const u32 query = ctx.r3.u32, flags = ctx.r4.u32;
  __imp__sub_828546A0(ctx, base);
  if (!On() || !query || Be32(query + 4) != kOcclusionQuery || !(flags & (kIssueBegin | kIssueEnd)))
    return;
  const u32 device = Be32(query);
  if (device)
    FlushDeferredVertices(device);  // the draws before it are queued first
  if (flags & kIssueBegin) {
    render_thread::Queue([query] {
      const int32_t index = ReportLocked();
      std::lock_guard lock(g_mutex);
      g_begin[query] = index;
      g_excluded.erase(query);
    });
  }
  if (flags & kIssueEnd) {
    std::vector<u32> blocks = Blocks(query);
    {
      // The 360 GPU's MEM_WRITE before the counts: GetData answers S_FALSE until the result is written. An older
      // result of the same query still on its way would overwrite this one: dropped.
      std::lock_guard lock(g_mutex);
      for (size_t i = 0; i < g_pending.size();)
        if (g_pending[i].query == query) {
          g_pending[i] = std::move(g_pending.back());
          g_pending.pop_back();
        } else {
          ++i;
        }
      for (const u32 va : blocks)
        if (auto *w = GuestPtr<be_u32>(va)) {
          w[4] = kSentinel;
          w[5] = kSentinel;
        }
    }
    render_thread::Queue([query, blocks = std::move(blocks)]() mutable {
      const int32_t index = ReportLocked();
      std::lock_guard lock(g_mutex);
      int32_t begin = -1;
      if (auto it = g_begin.find(query); it != g_begin.end()) {
        begin = it->second;
        g_begin.erase(it);
      }
      std::vector<std::pair<int32_t, int32_t>> excluded;
      if (auto it = g_excluded.find(query); it != g_excluded.end()) {
        excluded = std::move(it->second);
        g_excluded.erase(it);
      }
      g_pending.push_back({query, std::move(blocks), begin, index, std::move(excluded)});
    });
  }
  static std::atomic<bool> logged{false};
  if (!logged.exchange(true))
    RGPU_INFO("[queries] the game's first occlusion query: counted by the host GPU (samples passed)");
}

extern "C" REX_FUNC(sub_82854950) {
  const u32 data = ctx.r4.u32, size = ctx.r5.u32;
  if (On())
    Resolve();
  __imp__sub_82854950(ctx, base);
  // fnxf_xiii_2 (2026-11-18, fnxf_xiii_2_diag_queries): what the game got (the histogram reads 16 queries in a row;
  // one line each: S_OK / S_FALSE and the samples).
  if (REXCVAR_GET(fnxf_xiii_2_diag_queries) && data && size >= 4 && g_diag_lines.fetch_add(1) < 24000)
    RGPU_INFO("[queries] GetData: {} ({:08X}), {} samples", ctx.r3.u32 == 0 ? "S_OK" : "not ready", ctx.r3.u32,
              ctx.r3.u32 == 0 ? Be32(data) : 0u);
}

// fnxf_xiii_2 (2026-11-26, render/draw.cpp fnxf_xiii_2_edram_stencil): the renderer's own draws between these two calls
// (render thread, State().mutex held) are not counted by the game's open occlusion queries. The stencil copy's 8
// full-screen passes ran inside one (the game's query 400021F0, 397768 samples before; up to 7 x 921600 with them).
namespace renut::gpu {
void OcclusionQueriesExcludeBeginLocked() {
  g_exclude_begin = -1;
  if (!On())
    return;
  {
    std::lock_guard lock(g_mutex);
    if (g_begin.empty())
      return;
  }
  g_exclude_begin = ReportLocked();
}

void OcclusionQueriesExcludeEndLocked() {
  if (g_exclude_begin < 0)
    return;
  const int32_t end = ReportLocked();
  std::lock_guard lock(g_mutex);
  if (end >= 0)
    for (const auto &[query, begin] : g_begin)
      g_excluded[query].push_back({g_exclude_begin, end});
  g_exclude_begin = -1;
}
}  // namespace renut::gpu
