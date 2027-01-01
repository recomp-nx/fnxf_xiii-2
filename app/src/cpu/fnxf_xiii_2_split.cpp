// fnxf_xiii_2 (2026-12-31, from fnxf_xiii_lr): the split: the drawing half of a frame on a guest thread of its own, on the second window
// of the game's memory (rex/ppc/split.h), beside the update half on the main thread.
//
// A frame of the game (sub_82910538): the drawing's stages of the job manager in three runs (kStages: [0] .. [24] - 1, then [24] .. [208] once for each of
// the scene's passes (82AF5CD8), then [208] + 1 .. [280]; its jobs all the main thread's own), 8290D5C0 (a fence), run B ([280] + 1 .. [336]), 8295E758 (the
// last frame's GPU callback), 8290D5F8, 8290D5F0 (this frame's callback), the pacer 8290D8B8, then the runs C and D (the update). Here
// the drawing goes on the main thread up to its effect phase (82AF7498, with the four workers); then the jobs that are left
// and those of B are taken out of the queue, the copy of the memory is brought up to date and
// the drawing thread does them and what follows them up to the pacer, while the main thread goes on from the pacer. The main
// thread waits for it (the join) before it calls a function of the D3D device (REX_SPLIT_DEVICE) and at the end of the frame. The
// update's effect phases run beside the drawing of the effects: the drawing has its copy of them, what it writes to them does not go
// over what the update has written, and the one word both set and clear in turn is kept in order (g_cleared).
#include <rex/cvar.h>
#include <rex/once.h>  // fnxf_xiii_2 (2026-12-28, from mf2_nx)
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/ppc/split.h>
#include <rex/ppc/split_locks.h>
#include <rex/system/kernel_state.h>
#include <rex/system/thread_state.h>
#include <rex/system/xmemory.h>
#include <rex/system/xthread.h>

#include "fnxf_xiii_2_pch.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <vector>

#if defined(__SWITCH__) && defined(REX_SPLIT)
#include <arm_neon.h>
#include <switch.h>

#include "../../../sdk/src/core/guest_memory_switch.h"

REXCVAR_DECLARE(bool, fnxf_xiii_2_split);

// RexSplitStore1 .. 16 (rex/ppc/split.h): x16 a guest address, x17 the second window's base, x15 or v16 the bytes; every other register
// but x13 and x14 (16: x12 too) is kept (the flags and x30 are the caller's). The ranges are kHeapBegin .. and kDataBegin ... In them: the bytes the drawing's copy
// had against the first window's; equal: the first window's too (an exclusive pair: the update may be writing there).
static_assert(rex::split::kHeapBegin == 0x6A000000u && rex::split::kHeapEnd == 0x70000000u && rex::split::kDataBegin == 0x82C60000u &&
              rex::split::kDataEnd == 0x82EE0000u && rex::split::kWindowBit == 37);
// Held stores (g_rex_split_held not null: the HUD's job, see Hold): the drawing's copy only, and an entry of 16 bytes at that pointer:
// the address in the copy with the size in its top byte, and the bytes before. The list is full at its next multiple of 2 MB: then
// as without it. The pointer 1: the drawing's copy only, and no entry, but the page's card as if the update had written it: copied again at the
// next split (OwnScope).
#define FNXF_SPLIT_OWN \
  "adrp x13, g_rex_split_first\nldr x13, [x13, #:lo12:g_rex_split_first]\nsub x14, x16, x13\nlsr x14, x14, #12\nstrb wzr, [x13, x14]\nb 3f\n"
#define FNXF_SPLIT_HELD                                   \
  "adrp x13, g_rex_split_held\nldr x14, [x13, #:lo12:g_rex_split_held]\ncbnz x14, 6f\n7:\n"
// 'same': on to 3 when the copy has the value already (most of what the engine writes to its state): nothing to write then, and what the
// update may have written to the first window since is newer.
#define FNXF_SPLIT_ROUTINE(name, outside, same, inside)         \
  __asm__(".section .text." name ", \"ax\", %progbits\n" \
          ".global " name "\n.type " name ", %function\n.align 4\n" name ":\n" \
          "add x17, x17, w16, uxtw\n"                    \
          "lsr w13, w16, #24\n"                           \
          "sub w13, w13, #0x6A\n"                          \
          "cmp w13, #6\n"                                 \
          "b.lo 1f\n"                                    \
          "lsr w13, w16, #16\n"                           \
          "mov w14, #0x82C6\n"                            \
          "sub w13, w13, w14\n"                             \
          "cmp w13, #0x28\n"                              \
          "b.lo 1f\n" outside                            \
          "ret\n"                                        \
          "1: and x16, x17, #0xFFFFFFDFFFFFFFFF\n" same FNXF_SPLIT_HELD inside \
          "3: ret\n.size " name ", . - " name "\n.previous\n")
// (an address off its boundary, which the guest's processor allows: a plain load and store, an exclusive pair would fault)
#define FNXF_SPLIT_SCALAR(name, load, store, excl, exst, r, low, size, narrow)                                                           \
  FNXF_SPLIT_ROUTINE(name, store " " r "15, [x17]\n", load " " r "13, [x17]\ncmp " r "13, " r "15" narrow "\nb.eq 3f\n",                                                                         \
                     load " " r "13, [x17]\n" store " " r "15, [x17]\n" low                                                    \
                     "2: " excl " " r "14, [x16]\ncmp " r "14, " r "13\nb.ne 4f\n" exst " w14, " r "15, [x16]\ncbnz w14, 2b\nb 3f\n4: clrex\nb 3f\n"  \
                     "5: " load " " r "14, [x16]\ncmp " r "14, " r "13\nb.ne 3f\n" store " " r "15, [x16]\nb 3f\n" \
                     "6: tbz x14, #0, 8f\n" store " " r "15, [x17]\n" FNXF_SPLIT_OWN "8: tst x14, #0x1FFFE0\nb.eq 7b\nadd x14, x14, #16\nstr x14, [x13, #:lo12:g_rex_split_held]\n"                 \
                     load " " r "13, [x17]\n" store " " r "15, [x17]\nstr x13, [x14, #-8]\n"                                      \
                     "orr x13, x17, #" size "\nstr x13, [x14, #-16]\n")
FNXF_SPLIT_SCALAR("RexSplitStore1", "ldrb", "strb", "ldxrb", "stxrb", "w", "", "0x0100000000000000", ", uxtb");
FNXF_SPLIT_SCALAR("RexSplitStore2", "ldrh", "strh", "ldxrh", "stxrh", "w", "tst x16, #1\nb.ne 5f\n", "0x0200000000000000", ", uxth");
FNXF_SPLIT_SCALAR("RexSplitStore4", "ldr", "str", "ldxr", "stxr", "w", "tst x16, #3\nb.ne 5f\n", "0x0400000000000000", "");
FNXF_SPLIT_SCALAR("RexSplitStore8", "ldr", "str", "ldxr", "stxr", "x", "tst x16, #7\nb.ne 5f\n", "0x0800000000000000", "");
// (16: by its two halves, each on its own)
FNXF_SPLIT_ROUTINE("RexSplitStore16", "str q16, [x17]\n",
                   "ldp x13, x14, [x17]\nfmov x12, d16\ncmp x13, x12\numov x12, v16.d[1]\nccmp x14, x12, #0, eq\n"
                   "b.eq 3f\n",
                   ""
                   "ldr x13, [x17]\nldr x14, [x16]\ncmp x13, x14\nb.ne 2f\nfmov x12, d16\nstr x12, [x16]\n"
                   "2: ldr x13, [x17, #8]\nldr x14, [x16, #8]\ncmp x13, x14\nb.ne 4f\numov x12, v16.d[1]\nstr x12, [x16, #8]\n"
                   "4: str q16, [x17]\nb 3f\n"
                   "6: tbz x14, #0, 8f\nstr q16, [x17]\n" FNXF_SPLIT_OWN "8: tst x14, #0x1FFFE0\nb.eq 7b\nadd x14, x14, #32\nstr x14, [x13, #:lo12:g_rex_split_held]\n"
                   "ldr x13, [x17]\nstr x13, [x14, #-24]\nldr x13, [x17, #8]\nstr x13, [x14, #-8]\n"
                   "orr x13, x17, #0x0800000000000000\nstr x13, [x14, #-32]\nadd x13, x13, #8\nstr x13, [x14, #-16]\nstr q16, [x17]\n");

namespace rex::split {
// (rex/ppc/split.h) Both by the 64-byte line; only lines that are the state's alone.
void PayDevice() noexcept {
  g_any_unpaid = false;
  for (uint32_t l = 0; l < kDeviceLines; l += 8) {
    uint64_t some;
    std::memcpy(&some, g_unpaid + l, 8);
    if (!some)
      continue;
    std::memset(g_unpaid + l, 0, 8);
    for (; some; some &= some - 1) {
      const uint32_t at = (l + uint32_t(__builtin_ctzll(some)) / 8) * kDeviceLine;
      std::memcpy(g_device_host + at, g_state + at, kDeviceLine);
    }
  }
}
void TakeDevice() noexcept {
  g_device_touched = false;
  std::memset(g_device_host, 0, 40);  // its own marks for packets nobody makes
  for (uint32_t l = 0; l < kDeviceLines; l += 8) {
    uint64_t some;
    std::memcpy(&some, g_device_marks + l, 8);
    if (!some)
      continue;
    std::memset(g_device_marks + l, 0, 8);
    for (; some; some &= some - 1) {
      const uint32_t line = l + uint32_t(__builtin_ctzll(some)) / 8, at = line * kDeviceLine;
      if (!StateOffset(at) || std::memcmp(g_state + at, g_device_host + at, kDeviceLine) == 0)
        continue;
      std::memcpy(g_state + at, g_device_host + at, kDeviceLine);
      g_state_marks[line] = 1;
      if (at >= 0x780u && at < 0x2780u) {  // float constants: their group's bit (fnxf_xiii_2_native_device.h)
        const uint32_t group = (at - 0x780u) / kDeviceLine;
        g_state[(group / 64) * 8 + (group & 63) / 8] |= uint8_t(0x80u >> (group & 7));
      }
    }
  }
}
}  // namespace rex::split

extern "C" {
[[gnu::visibility("hidden")]] uint64_t *volatile g_rex_split_held = nullptr;  // (the drawing thread's)
volatile uint32_t g_rex_split_waiter = 0;
// (rex/ppc/split_locks.h)
const void *volatile g_rex_split_want = nullptr;
volatile uint32_t g_rex_split_main = 0;
volatile uint32_t g_rex_split_main_handle = 0;
[[gnu::visibility("hidden")]] uint8_t *volatile g_rex_split_first = nullptr;  // the first window

void RexSplitThrough(uint8_t *base, uint32_t ea, uint32_t bytes) noexcept {
  using namespace rex::split;
  const bool own = reinterpret_cast<uintptr_t>(g_rex_split_held) == 1;
  const auto part = [&](uint32_t begin, uint32_t end) {
    const uint64_t lo = ea > begin ? ea : begin;
    const uint64_t hi = uint64_t(ea) + bytes < end ? uint64_t(ea) + bytes : end;
    if (lo >= hi)
      return;
    if (own)
      std::memset(Real(base) + (lo >> 12), 0, ((hi - 1) >> 12) - (lo >> 12) + 1);
    else
      std::memcpy(Real(base) + lo, base + lo, hi - lo);
  };
  part(kHeapBegin, kHeapEnd);
  part(kDataBegin, kDataEnd);
}
}

REX_EXTERN(__imp__sub_829103C0);  // (first stage, last stage, argument): a run of the job manager
REX_EXTERN(__imp__sub_8290D5C0);
REX_EXTERN(__imp__sub_8295E758);
REX_EXTERN(__imp__sub_8290D5F8);
REX_EXTERN(__imp__sub_8290D5F0);
REX_EXTERN(__imp__sub_8290D618);
REX_EXTERN(__imp__sub_829181C8);
REX_EXTERN(__imp__sub_82BF4258);
REX_EXTERN(__imp__sub_82517F68);
REX_EXTERN(__imp__sub_82517DF0);
REX_EXTERN(__imp__sub_8255D940);
REX_EXTERN(__imp__sub_827CD6F0);
REX_EXTERN(__imp__sub_827CDC00);
REX_EXTERN(__imp__sub_827CE440);
REX_EXTERN(__imp__sub_827CE5D0);
REX_EXTERN(__imp__sub_828E17E8);
REX_EXTERN(__imp__sub_828E18C8);
REX_EXTERN(__imp__sub_828E0318);
REX_EXTERN(__imp__sub_82BF4738);
REX_EXTERN(__imp__sub_82590988);
REX_EXTERN(__imp__sub_8297EC60);
REX_EXTERN(__imp__sub_82986640);
REX_EXTERN(__imp__sub_82986838);
REX_EXTERN(__imp__sub_82980028);
REX_EXTERN(__imp__sub_82980218);
REX_EXTERN(__imp__sub_8297FBF8);
REX_EXTERN(__imp__sub_828A2B30);
REX_EXTERN(__imp__sub_828A29E0);
REX_EXTERN(__imp__sub_828A2A88);
REX_EXTERN(__imp__sub_828DE6E0);
REX_EXTERN(sub_828DFFF8);
REX_EXTERN(sub_828ED9E0);
REX_EXTERN(sub_82985088);
REX_EXTERN(sub_828E0028);
REX_EXTERN(__imp__sub_828DEB60);
REX_EXTERN(__imp__sub_828E4020);
REX_EXTERN(__imp__sub_828E0058);
REX_EXTERN(__imp__sub_828E3D38);
REX_EXTERN(__imp__sub_828DEA28);
REX_EXTERN(sub_82AF5CD8);
REX_EXTERN(__imp__sub_8251CC60);
REX_EXTERN(__imp__sub_82591748);
REX_EXTERN(__imp__sub_828DE748);
REX_EXTERN(__imp__sub_82597430);
REX_EXTERN(__imp__sub_828B9078);  // an effect phase
REX_EXTERN(sub_82886310);
REX_EXTERN(sub_82886250);

namespace renut::gpu {
void DrawingBegins();  // (render/draw.h)
}

namespace fnxf_xiii_2::split {
namespace {
constexpr uint32_t kStages = 0x82154510u;       // the stages' numbers (above): words at 0, 24, 208, 280, 336
constexpr uint32_t kPasses = 0x82EB141Cu;       // -> what 82AF5CD8 counts the scene's passes of
constexpr uint32_t kManager = 0x82E9A010u;      // -> the job manager: +12 the queue, +32 what runs a job
constexpr uint32_t kPacer = 0x82EA1780u;        // -> what 8290D5C0 .. 8290D5F0 take
inline uint32_t Word(const uint8_t *base, uint32_t ea) {
  uint32_t v;
  std::memcpy(&v, base + ea, 4);
  return __builtin_bswap32(v);
}
// The jobs that may have the drawing's effect phase (the main thread and the four effect workers together,
// 828B9078; never the drawing thread's): one or the other has it, by the bytes 68 to 70 of an object. The split comes after it.
constexpr uint32_t kEffectEarly = 0x82AF7498u;  // +68 and +69
constexpr uint32_t kEffectLate = 0x82AFC6C0u;   // +68, +70 and not +69
constexpr uint32_t kEffectFlags = 0x82EA1784u;  // -> the object
inline uint32_t EffectTarget(const uint8_t *base) {
  const uint8_t *o = base + Word(base, kEffectFlags);
  return o[68] && !o[69] && o[70] ? kEffectLate : kEffectEarly;
}
// A job of run B ends the HUD's drawing: device state (the drawing thread's) and 82597430, which gives the frame's HUD lists back
// under the HUD's lock. That one is the main thread's: it works on lists the update fills again right after. The drawing has them
// in its copy.
constexpr uint32_t kHudEnd = 0x8290F580u;  // (822570C0 of its object)
constexpr uint32_t kHudGiveBack = 0x82597430u;
constexpr uint32_t kEmpty = 0xFFFFFFFFu;

// The drawing thread: core 2, one priority above the game's threads (2026-12-30: the effect workers have the core while it waits, not beside it).
constexpr int kCore = 2;
constexpr u32 kPriority = 0x3A;

bool On() {
  static std::atomic<int8_t> on_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool on = rex::OnceFlag(on_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_split)); });
  return on;
}

// ---- the copy -------------------------------------------------------------------------------------------------------------
RexGmRange g_parts[256];
size_t g_part_count = 0;
bool g_first_copy = true;

void ReadParts() {
  size_t n = RexGmPrivateParts(g_parts, 256);
  if (n > 256 && g_part_count != 256)
    REXLOG_ERROR("[split] the drawing's own memory is in {} parts: too many", n);
  n = n < 256 ? n : 256;
  // (without its own cards)
  g_part_count = size_t(std::remove_if(g_parts, g_parts + n, [](const RexGmRange &r) { return r.end <= 0x100000; }) - g_parts);
}

// The pages written since the last time, from the first window to the second. A card stands for its page and what a store at the
// page's end may write of the next (tools/store_cards.py), so a page is taken with its own card or the one before. All
// cards are set back before the first page is copied: a store that finds its card's byte written already is long done then.
// The pages to copy at a split: both threads take them, some at a time (the drawing thread has nothing else to do then).
// Most of them are copied before that, after the join: the main thread goes on to the next split (3 ms) and the drawing thread has
// nothing to do. What is written after that has its card again and is copied at the split.
struct Pages {
  std::vector<uint32_t> list;
  std::atomic<uint32_t> next{0}, done{0};
};
Pages g_early, g_pages;
// (2026-12-30) A page the start of the next frame writes again (it was among the last split's) is not copied early but at the split, once: some 500 of
// 1200 were copied twice, beside the main thread at the part the frame waits for. g_later: left for the split, whether it is written again or not,
// and until there is one (a frame without a split keeps them).
std::vector<uint32_t> g_later;
std::vector<uint8_t> g_was_late;  // a page (its number): in the last split's list
void LeaveForTheSplit(std::vector<uint32_t> &early) {
  if (g_was_late.empty())
    return;
  size_t kept = 0;
  for (const uint32_t p : early) {
    if (g_was_late[p])
      g_later.push_back(p);
    else
      early[kept++] = p;
  }
  early.resize(kept);
}
void TakeLeft(std::vector<uint32_t> &pages) {
  if (g_was_late.empty())
    g_was_late.resize(1u << 20);
  static std::vector<uint32_t> last;  // the last split's
  for (const uint32_t p : last)
    g_was_late[p] = 0;
  for (const uint32_t p : pages)
    g_was_late[p] = 1;
  last = pages;
  for (const uint32_t p : g_later)
    if (!g_was_late[p])
      pages.push_back(p);
  g_later.clear();
}
constexpr uint32_t kPagesAtOnce = 16;
void CopyPages(Pages &pages, uint8_t *base, uint8_t *second) {
  const uint32_t n = uint32_t(pages.list.size());
  uint32_t i;
  while ((i = pages.next.fetch_add(kPagesAtOnce, std::memory_order_acq_rel)) < n) {
    const uint32_t end = i + kPagesAtOnce < n ? i + kPagesAtOnce : n;
    for (uint32_t k = i; k < end; ++k)
      std::memcpy(second + (uint64_t(pages.list[k]) << 12), base + (uint64_t(pages.list[k]) << 12), 4096);
    pages.done.fetch_add(end - i, std::memory_order_acq_rel);
  }
  while (pages.done.load(std::memory_order_acquire) != n)  // (what the other thread still copies: 40 us at most, if it is not held up)
    svcSleepThread(YieldType_WithoutCoreMigration);
}
// Which pages: written since the last time, by their store cards; not those only the drawing has written (its cards are its own:
// guest_gpu_memory.cpp): it writes to both.
void FindPages(Pages &into, uint8_t *base) {
  std::vector<uint32_t> &pages = into.list;
  pages.clear();
  ReadParts();
  for (size_t i = 0; i < g_part_count; ++i) {
    const uint32_t first = uint32_t(g_parts[i].begin >> 12), end = uint32_t(g_parts[i].end >> 12);
    bool before = false;
    for (uint32_t p = first; p < end; ++p) {
      if (!before && !(p & 7) && p + 8 <= end) {
        uint64_t eight;
        std::memcpy(&eight, base + p, 8);
        if (eight == 0x0101010101010101ull) {
          p += 7;
          continue;
        }
      }
      const bool written = base[p] != 1;
      if (written)
        base[p] = 1;
      if (written || before || g_first_copy)
        pages.push_back(p);
      before = written;
    }
  }
  std::atomic_thread_fence(std::memory_order_seq_cst);
  g_first_copy = false;
  into.done.store(0, std::memory_order_relaxed);
  into.next.store(0, std::memory_order_release);
}

// ---- the thread -----------------------------------------------------------------------------------------------------------
struct Work {
  std::vector<uint32_t> a, b;  // jobs
  uint32_t run = 0, pacer = 0;
};
Work g_work;
Mutex g_mutex;
CondVar g_start, g_done, g_lock_free;
// The main thread: in the join; in a lock's queue. What the drawing has gone through meanwhile and not left yet.
std::atomic<bool> g_parked{false}, g_stands{false};
std::atomic<uint32_t> g_lent{0};
Handle g_main_handle = INVALID_HANDLE, g_drawing_handle = INVALID_HANDLE;
bool g_pending = false;                 // work given (under g_mutex)
bool g_copy_early = false;              // pages to copy before that (under g_mutex)
std::atomic<bool> g_busy{false};        // given and not done
bool g_split_frame = false;             // the main thread: this frame's drawing went to the thread
uint8_t *g_second = nullptr;
rex::system::object_ref<rex::system::XHostThread> g_thread;

constexpr uint32_t kHudJob = 0x82915578u;
// The mark of an effect in the list of those to draw (bit 1 of its byte 344): the drawing sets it (828DE6E0). With it and the marks
// of its parts the update sees that an effect is still to be drawn (828DEB60, 828E4020) and leaves it alone until then. So it goes to both windows
// at once, and those two wait until the drawing has made its lists (the last of them is the HUD's).
std::atomic<bool> g_lists_made{true};
// (OwnScope) The drawing thread's: in a function that asks a scene for its objects; the room for the vectors of this frame's answers.
int g_asks = 0;
uint32_t g_room = 0, g_room_used = 0;
constexpr uint32_t kRoomBytes = 512 * 1024;
// (At most 10 ms: the drawing may want a lock of the game's that the one who waits holds.)
void WaitForLists() {
  if (g_lists_made.load(std::memory_order_acquire))
    return;
  const u64 until = armGetSystemTick() + armNsToTicks(10000000);
  while (!g_lists_made.load(std::memory_order_acquire) && armGetSystemTick() < until)
    svcSleepThread(YieldType_WithoutCoreMigration);
}
// The byte's other bits are the update's: it writes the whole byte, the drawing one bit of it.
Mutex g_mark_mutex;
struct MarkLock {
  MarkLock() { mutexLock(&g_mark_mutex); }
  ~MarkLock() { mutexUnlock(&g_mark_mutex); }
};
void Hold();
void EndHold();
void Draw(PPCContext &ctx, uint8_t *base, const Work &work) {
  const uint32_t sp = ctx.r1.u32;
  const uint32_t arg = sp - 0x40;  // the runs' argument: a zero, as sub_82910538 gives A and B
  std::memset(base + arg, 0, 4);
  g_room_used = 0;
  ctx.r1.u64 = sp - 0x100;
  const auto run = [&](const std::vector<uint32_t> &jobs) {
    for (const uint32_t job : jobs) {
      ctx.r3.u64 = 0;
      ctx.r4.u64 = job;
      ctx.r5.u64 = arg;
      const bool hud = Word(base, job + 16) == kHudJob;
      if (hud)
        Hold();
      REX_CALL_INDIRECT_FUNC(work.run);
      if (hud)
        EndHold();
      if (hud)
        g_lists_made.store(true, std::memory_order_release);
    }
  };
  // The steps between and after the runs keep the frame in step with the GPU and the display, in words they share with the display's
  // callback (82887E18) under a lock: on the first window.
  auto *const state = rex::runtime::ThreadState::Get();
  const auto shared = [&](PPCFunc *step) {
    state->window = nullptr;
    ctx.r3.u64 = work.pacer;
    step(ctx, rex::split::Real(base));
    state->window = base;
  };
  run(work.a);
  g_lists_made.store(true, std::memory_order_release);
  shared(__imp__sub_8290D5C0);
  run(work.b);
  shared(__imp__sub_8295E758);
  shared(__imp__sub_8290D5F8);
  shared(__imp__sub_8290D5F0);
  ctx.r1.u64 = sp;
}

// Blocks of the game's heaps freed while the drawing runs, by whatever thread: they stay as they are until it is done. A store of the drawing
// goes to the first window where the bytes there are still what the copy had: in a block already given to something else that could be so by
// chance (a zero, a 1.0), and the new object would get it. So nothing the drawing still knows is given out again before it is done.
struct Freed {
  uint32_t heap, block;
};
Mutex g_freed_mutex;
std::atomic<bool> g_keep_freed{false};   // from the split until the join
std::vector<Freed> g_freed;              // (under the mutex)
std::vector<Freed> g_to_free;            // the last frame's: the drawing thread's from the join on
std::atomic<bool> g_freeing{false};      // there are some in it
bool KeepFreed(uint32_t heap, uint32_t block) {
  if (!block || !g_keep_freed.load(std::memory_order_acquire))
    return false;
  mutexLock(&g_freed_mutex);
  const bool keep = g_keep_freed.load(std::memory_order_relaxed);
  if (keep)
    g_freed.push_back({heap, block});
  mutexUnlock(&g_freed_mutex);
  return keep;
}
// The join, on the main thread, the drawing thread waiting for work: what it wrote is all in place.
void EndKeep() {
  mutexLock(&g_freed_mutex);
  g_keep_freed.store(false, std::memory_order_release);
  g_to_free.swap(g_freed);
  mutexUnlock(&g_freed_mutex);
  g_freeing.store(!g_to_free.empty(), std::memory_order_release);
}
void FreeKept(PPCContext &ctx, uint8_t *base) {
  if (g_to_free.empty())
    return;
  auto *const state = rex::runtime::ThreadState::Get();
  state->window = nullptr;
  const uint64_t sp = ctx.r1.u64;
  ctx.r1.u64 = sp - 0x100;
  for (const Freed &b : g_to_free) {
    ctx.r3.u64 = b.heap;
    ctx.r4.u64 = b.block;
    __imp__sub_828A29E0(ctx, rex::split::Real(base));
  }
  ctx.r1.u64 = sp;
  state->window = base;
  g_to_free.clear();
  g_freeing.store(false, std::memory_order_release);
}

// (Setting) The places the update itself has set since the split.
struct Place {
  PPCFunc *set;
  uint32_t object;
};
Mutex g_places_mutex;
std::atomic<bool> g_settings_open{false};  // from the split until the notes are carried out
std::vector<Place> g_update_set;           // (under the mutex) what the update has set since
void NoteUpdateSet(PPCFunc *set, uint32_t object) {
  if (!g_settings_open.load(std::memory_order_acquire))
    return;
  mutexLock(&g_places_mutex);
  g_update_set.push_back({set, object});
  mutexUnlock(&g_places_mutex);
}

int ThreadMain() {
  svcSetThreadCoreMask(CUR_THREAD_HANDLE, kCore, 1u << kCore);
  svcSetThreadPriority(CUR_THREAD_HANDLE, kPriority);
  auto *state = rex::runtime::ThreadState::Get();
  state->window = g_second;
  g_drawing_handle = threadGetCurHandle();
  PPCContext &ctx = *state->context();
  rex::split::g_state_owner[1] = ctx.r13.u32;
  for (;;) {
    mutexLock(&g_mutex);
    while (!g_pending && !g_copy_early)
      condvarWait(&g_start, &g_mutex);
    const bool work = std::exchange(g_pending, false);
    g_copy_early = false;
    mutexUnlock(&g_mutex);
    FreeKept(ctx, g_second);
    if (!work) {
      CopyPages(g_early, rex::split::Real(g_second), g_second);
      continue;
    }
    CopyPages(g_pages, rex::split::Real(g_second), g_second);
    Draw(ctx, g_second, g_work);
    mutexLock(&g_mutex);
    g_busy.store(false, std::memory_order_release);
    condvarWakeAll(&g_done);
    mutexUnlock(&g_mutex);
  }
  return 0;
}

bool Ready() {
  static bool tried = false;
  if (tried)
    return g_thread != nullptr;
  g_second = RexGmSecondBase();  // (made with the GPU's mapping of the game's memory: guest_gpu_memory.cpp)
  if (!g_second)
    return false;
  tried = true;
  g_rex_split_first = rex::split::Real(g_second);
  mutexInit(&g_mutex);
  mutexInit(&g_freed_mutex);
  mutexInit(&g_places_mutex);
  condvarInit(&g_start);
  condvarInit(&g_done);
  condvarInit(&g_lock_free);
  g_thread = rex::system::object_ref<rex::system::XHostThread>(
      new rex::system::XHostThread(rex::system::kernel_state(), 512 * 1024, 0, [] { return ThreadMain(); }));
  g_thread->set_name("fnxf_xiii_2 drawing");
  if (g_thread->Create() != 0) {
    REXLOG_ERROR("[split] the drawing thread could not be made");
    g_thread = nullptr;
    return false;
  }
  return true;
}

// The mark of an effect's part (bit 1 of the halfword at +4 of its material): the drawing clears it after the part is drawn
// (828E0318), the update sets it again (828DE748). In the game's order the update's comes last, and a set mark looks the same before
// and after. So the drawing clears it in its copy only and notes where; at the join the first window's marks are cleared too, but
// for those the update has set since the split.
struct Mark {
  uint32_t at;
  uint64_t before;  // the 8 bytes round it: another value there now, and the part is gone
};
std::vector<Mark> g_cleared;                 // the drawing thread's until the join
constexpr uint32_t kSetSlots = 1u << 14;     // (some 400 marks a frame at the Ark)
uint32_t g_set[kSetSlots] = {};
std::vector<uint32_t> g_set_used;
uint32_t *SetSlot(uint32_t ea) {
  for (uint32_t i = (ea * 0x9E3779B1u) >> 18;; i = (i + 1) & (kSetSlots - 1))
    if (!g_set[i] || g_set[i] == ea)
      return &g_set[i];
}
void NoteSet(uint32_t ea) {
  uint32_t *const slot = SetSlot(ea);
  if (*slot || g_set_used.size() > kSetSlots / 2)
    return;
  *slot = ea;
  g_set_used.push_back(uint32_t(slot - g_set));
}
// The HUD. The game lays its widgets out twice a frame with the same functions (82590988, 82591018): in the drawing's job 82915578 and in
// the update. Each pass sets bits in a widget's flags (+228; bit 0 hides it) and takes them back: beside each other, one could read the
// other's passing bits and leave them there for good. So what the widgets' functions write in that job is held back (FNXF_SPLIT_HELD):
// the drawing sees it in its copy; the first window gets what is left of it at the join, where the update has not written since. Only
// theirs, not the whole job's: it also sets words to 0 that are counted up or locked with interlocked instructions after, which work
// on the first window.
constexpr size_t kHeldBytes = size_t(2) << 20;
constexpr uint32_t kHeldSlots = 1u << 18;
struct Held {
  uint64_t at, before;  // at: the address in the drawing's copy, the size in the top byte
};
uint64_t *g_held_first = nullptr;
uint64_t *g_held_next = nullptr;  // not null: in the HUD's job
uint32_t *g_held_slot = nullptr;  // (index + 1 of an address's first entry)
std::vector<Held> g_held;         // the changes that are left, until the join
std::vector<uint32_t> g_held_used;
std::vector<uint64_t> g_flags;    // the flags' words of the widgets the job laid out
inline uint64_t HeldNow(uint64_t at) {
  uint64_t v = 0;
  std::memcpy(&v, reinterpret_cast<const void *>(at & ~(0xFFull << 56)), at >> 56);
  return v;
}
void Hold() {
  if (!g_held_first) {
    auto *const room = static_cast<uint8_t *>(std::aligned_alloc(kHeldBytes, kHeldBytes * 2));
    g_held_slot = static_cast<uint32_t *>(std::calloc(kHeldSlots, 4));
    if (!room || !g_held_slot)
      rex::FatalError("the split: no memory for the held stores");
    g_held_first = reinterpret_cast<uint64_t *>(room + 32);
  }
  g_held_next = g_held_first;
}
// For the time of a widget's function on the drawing thread in the HUD's job.
struct HeldScope {
  const bool on;
  explicit HeldScope(const uint8_t *base) : on(rex::split::Second(base) && g_held_next && !g_rex_split_held) {
    if (on)
      g_rex_split_held = g_held_next;
  }
  ~HeldScope() {
    if (!on)
      return;
    g_held_next = g_rex_split_held;
    g_rex_split_held = nullptr;
  }
};
void EndHold() {
  const auto *const first = reinterpret_cast<const Held *>(g_held_first);
  const size_t n = reinterpret_cast<const Held *>(g_held_next) - first;
  g_held_next = nullptr;
  for (size_t i = 0; i < n; ++i) {
    uint32_t s = uint32_t((first[i].at * 0x9E3779B97F4A7C15ull) >> 46);
    while (g_held_slot[s] && first[g_held_slot[s] - 1].at != first[i].at)
      s = (s + 1) & (kHeldSlots - 1);
    if (g_held_slot[s])
      continue;
    g_held_slot[s] = uint32_t(i + 1);
    g_held_used.push_back(s);
    if (HeldNow(first[i].at) != first[i].before)
      g_held.push_back(first[i]);
  }
  for (const uint32_t s : g_held_used)
    g_held_slot[s] = 0;
  g_held_used.clear();
}
void ApplyHeld(uint8_t *base) {
  // A widget's bit 2 (it has to be laid out) set by the update stays set: one more layout, not one too few.
  constexpr uint32_t kLayOut = __builtin_bswap32(4u);
  for (const uint64_t at : g_flags) {
    uint32_t mine, now;
    std::memcpy(&mine, reinterpret_cast<const void *>(at), 4);
    std::memcpy(&now, rex::split::Real(reinterpret_cast<const uint8_t *>(at)), 4);
    if (now & ~mine & kLayOut) {
      mine |= kLayOut;
      std::memcpy(reinterpret_cast<void *>(at), &mine, 4);
    }
  }
  g_flags.clear();
  for (const Held &h : g_held) {
    const uint64_t size = h.at >> 56, value = HeldNow(h.at);
    auto *const to = rex::split::Real(reinterpret_cast<uint8_t *>(h.at & ~(0xFFull << 56)));
    base[uint64_t(to - base) >> 12] = 0;
    if (std::memcmp(to, &h.before, size) == 0)
      std::memcpy(to, &value, size);
  }
  g_held.clear();
}

void ClearDrawn() {
  uint8_t *const base = rex::split::Real(g_second);
  ApplyHeld(base);
  for (const auto [ea, before] : g_cleared) {
    uint64_t now;
    std::memcpy(&now, base + (ea & ~7u), 8);
    if ((now ^ before) & ~(uint64_t(2) << ((ea & 7) * 8 + 8)))
      continue;
    if (*SetSlot(ea) == ea)
      g_second[ea + 1] |= 2;
    else
      base[ea + 1] &= uint8_t(~2u);
  }
  g_cleared.clear();
  for (const uint32_t i : g_set_used)
    g_set[i] = 0;
  g_set_used.clear();
}

void Wait() {
  if (!g_rex_split_waiter && !g_busy.load(std::memory_order_acquire))
    return;
  mutexLock(&g_mutex);
  if (threadGetCurHandle() == g_main_handle) {
    g_parked.store(true);
    condvarWakeAll(&g_lock_free);
  }
  int seconds = 0;
  while (g_busy.load(std::memory_order_acquire)) {
    if (condvarWaitTimeout(&g_done, &g_mutex, 1000000000ull) != 0 && ++seconds <= 5)
      REXLOG_ERROR("[split] the main thread has waited {} s for the drawing", seconds);
  }
  g_parked.store(false);
  mutexUnlock(&g_mutex);
  g_rex_split_waiter = 0;
  ClearDrawn();
  EndKeep();
  FindPages(g_early, rex::split::Real(g_second));
  LeaveForTheSplit(g_early.list);
  mutexLock(&g_mutex);
  g_copy_early = true;
  condvarWakeOne(&g_start);
  mutexUnlock(&g_mutex);
}

// ---- the job manager ------------------------------------------------------------------------------------------------------
// The queue's lists of a stage: 5 list heads (next at +4) of 8 bytes: shared, the main thread's, the three workers'.
bool Eligible(const uint8_t *base, uint32_t queue, uint32_t stage) {
  const uint32_t e = Word(base, queue + 12) + stage * 40;
  for (const uint32_t list : {16u, 24u, 32u})
    if (Word(base, e + list + 4) != e + list)
      return false;
  return true;
}
template <typename F>
void EachJob(const uint8_t *base, uint32_t queue, uint32_t stage, F &&f) {
  const uint32_t e = Word(base, queue + 12) + stage * 40;
  for (const uint32_t head : {e + 8, e})
    for (uint32_t n = Word(base, head + 4), i = 0; n != head && i < 4096; n = Word(base, n + 4), ++i)
      f(n);
}
// Out of the queue as sub_82886578 takes them: the stage's own list, then the shared one.
void Take(PPCContext &ctx, uint8_t *base, uint32_t queue, uint32_t stage, std::vector<uint32_t> &jobs) {
  ctx.r3.u64 = queue;
  ctx.r4.u64 = stage;
  sub_82886310(ctx, base);
  if (!ctx.r3.u32)
    return;
  for (const uint32_t list : {0u, kEmpty}) {
    for (;;) {
      ctx.r3.u64 = queue;
      ctx.r4.u64 = stage;
      ctx.r5.s64 = int32_t(list);
      sub_82886250(ctx, base);
      if (!ctx.r3.u32)
        break;
      jobs.push_back(ctx.r3.u32);
    }
  }
}

// Whether the job's 822570C0 will come to 82597430: its object's word 1440, and one of its two calls through a class.
bool GivesHudBack(const uint8_t *base, uint32_t object) {
  if (!Word(base, object + 1440))
    return false;
  const uint32_t first = Word(base, 0x82E45F7Cu), second = Word(base, 0x82E86E60u);
  return (first && Word(base, Word(base, first) + 20) == kHudGiveBack) || (second && Word(base, Word(base, second) + 88) == kHudGiveBack);
}

// The scene's stages (the run [24] .. [208]): true when what is left of them after the effect phase, and the drawing after them, went to the
// drawing thread.
bool Split(PPCContext &ctx, uint8_t *base) {
  const uint32_t first = ctx.r3.u32, last = Word(base, kStages + 280), arg = ctx.r5.u32, last_b = Word(base, kStages + 336);
  if (!Ready())
    return false;
  const uint32_t manager = Word(base, kManager), queue = Word(base, manager + 12);
  uint32_t at = kEmpty, late = kEmpty;
  bool ok = last >= first && last_b >= last && last_b - first < 512;
  for (uint32_t s = first; ok && s <= last_b; ++s) {
    ok = Eligible(base, queue, s);
    if (s <= last)
      EachJob(base, queue, s, [&](uint32_t job) {
        if (Word(base, job + 16) == kEffectEarly)
          at = s;
        else if (Word(base, job + 16) == kEffectLate)
          late = s;
      });
  }
  if (!ok || at == kEmpty || at == last)
    return false;  // (the workers have jobs in it, or it has no effect phase)
  ctx.r4.u64 = at;
  __imp__sub_829103C0(ctx, base);  // up to the effect phase
  if (late != kEmpty && late > at && EffectTarget(base) == kEffectLate) {
    ctx.r3.u64 = at + 1;
    ctx.r4.u64 = at = late;
    ctx.r5.u64 = arg;
    __imp__sub_829103C0(ctx, base);
  }
  const PPCContext saved = ctx;
  g_work.a.clear();
  g_work.b.clear();
  for (uint32_t s = at + 1; s <= last; ++s)
    Take(ctx, base, queue, s, g_work.a);
  for (uint32_t s = last + 1; s <= last_b; ++s)
    Take(ctx, base, queue, s, g_work.b);
  bool give_back = false;
  for (const uint32_t job : g_work.b)
    if (Word(base, job + 16) == kHudEnd)
      give_back = GivesHudBack(base, Word(base, job + 12));
  ctx = saved;
  g_work.run = Word(base, manager + 32);
  g_work.pacer = Word(base, kPacer);
  CopyPages(g_early, base, g_second);  // (what the drawing thread has not copied yet)
  g_keep_freed.store(true, std::memory_order_release);
  g_settings_open.store(true, std::memory_order_release);
  FindPages(g_pages, base);
  TakeLeft(g_pages.list);
  mutexLock(&g_mutex);
  g_lists_made.store(false, std::memory_order_release);
  g_busy.store(true, std::memory_order_release);
  g_pending = true;
  g_rex_split_main_handle = g_main_handle = threadGetCurHandle();
  g_rex_split_main = Word(base, ctx.r13.u32 + 0x100);
  g_rex_split_waiter = ctx.r13.u32;
  rex::split::g_state_owner[0] = ctx.r13.u32;
  condvarWakeOne(&g_start);
  mutexUnlock(&g_mutex);
  CopyPages(g_pages, base, g_second);  // (with the drawing thread; nothing may be written before all are copied)
  g_split_frame = true;
  if (give_back)
    __imp__sub_82597430(ctx, base);
  return true;
}

uint32_t Passes(PPCContext &ctx, uint8_t *base) {
  const PPCContext saved = ctx;
  ctx.r3.u64 = Word(base, kPasses);
  sub_82AF5CD8(ctx, base);
  const uint32_t n = ctx.r3.u32;
  ctx = saved;
  return n;
}

// What an effect sets for the picture when it is drawn (829DEC10): a setting is a block of memory at a place of the object of settings, made,
// written over or freed by 827CD6F0, 827CDC00, 827CE440 and 827CE5D0. The update reads and frees them too, without a lock: to the game the drawing is
// done by then. So the drawing thread only notes what is to be set, and the main thread sets it when the next frame begins.
// What the update sets or takes away itself after the split (an effect that ends takes its setting away: 829DF4C8) comes after the drawing in the game's
// order, so it stands and the drawing's note for the same place is left out. (A note carried out after it left the setting of an effect that was gone.)
struct Setting {
  PPCFunc *set;
  uint32_t object;
  bool some;  // else: taken away
  alignas(16) uint8_t value[176];
};
std::vector<Setting> g_settings;  // the drawing thread's while it draws, the main thread's after the join
void NoteSetting(PPCFunc *set, const PPCContext &ctx, const uint8_t *base, uint32_t size) {
  Setting s{set, ctx.r3.u32, ctx.r4.u32 != 0, {}};
  if (s.some)
    std::memcpy(s.value, base + ctx.r4.u32, size);
  g_settings.push_back(s);
}
void ApplySettings(PPCContext &ctx, uint8_t *base) {
  if (!g_settings_open.load(std::memory_order_relaxed))
    return;
  mutexLock(&g_places_mutex);
  g_settings_open.store(false, std::memory_order_release);
  std::erase_if(g_settings, [](const Setting &s) {
    return std::any_of(g_update_set.begin(), g_update_set.end(), [&](const Place &p) { return p.set == s.set && p.object == s.object; });
  });
  g_update_set.clear();
  mutexUnlock(&g_places_mutex);
  if (g_settings.empty())
    return;
  const PPCContext saved = ctx;
  const uint32_t value = (saved.r1.u32 - 0x100) & ~15u;
  for (const Setting &s : g_settings) {
    if (base[s.object])
      continue;  // (this one keeps the address it is given, not the value: the caller's stack)
    std::memcpy(base + value, s.value, sizeof(s.value));
    ctx.r1.u64 = value - 0x80;
    ctx.r3.u64 = s.object;
    ctx.r4.u64 = s.some ? value : 0;
    s.set(ctx, base);
  }
  ctx = saved;
  g_settings.clear();
}

// On the main thread (the first window) in a frame that was split.
bool Skips(const uint8_t *base) { return g_split_frame && !rex::split::Second(base); }
}  // namespace
}  // namespace fnxf_xiii_2::split

using namespace fnxf_xiii_2::split;

extern "C" [[gnu::noinline]] void RexSplitJoin(void) noexcept { Wait(); }
// rex/ppc/split_locks.h
extern "C" int RexSplitRole(void) noexcept {
  const Handle self = threadGetCurHandle();
  return self == g_drawing_handle ? 1 : g_rex_split_waiter && self == g_main_handle ? 2 : 0;
}
extern "C" void RexSplitWantWait(const void *lock) noexcept {
  mutexLock(&g_mutex);
  g_rex_split_want = lock;
  condvarWaitTimeout(&g_lock_free, &g_mutex, 200000);
  g_rex_split_want = nullptr;
  mutexUnlock(&g_mutex);
}
extern "C" bool RexSplitMayEnter(uint64_t waited) noexcept {
  g_lent.fetch_add(1);  // (before the look: RexSplitStands clears its mark, then looks here)
  if (g_parked.load() || (waited >= rex::split::kSplitLendAfterNs && g_stands.load()))
    return true;
  g_lent.fetch_sub(1);
  return false;
}
extern "C" void RexSplitReturned(void) noexcept {
  if (g_lent.fetch_sub(1) == 1 && !g_parked.load())
    RexSplitFreed();
}
extern "C" void RexSplitStands(bool stands) noexcept {
  g_stands.store(stands);
  if (stands || !g_lent.load())
    return;
  // (while it waits here it stands still too: the drawing may want what it has just been given)
  g_stands.store(true);
  mutexLock(&g_mutex);
  do {
    while (g_lent.load())
      condvarWaitTimeout(&g_lock_free, &g_mutex, 200000);
    g_stands.store(false);
  } while (g_lent.load() && (g_stands.store(true), true));
  mutexUnlock(&g_mutex);
}
extern "C" void RexSplitFreed(void) noexcept {
  mutexLock(&g_mutex);
  condvarWakeAll(&g_lock_free);
  mutexUnlock(&g_mutex);
}

extern "C" REX_FUNC(sub_829103C0) {
  if (On()) {
    const uint32_t first = ctx.r3.u32;
    if (first == Word(base, kStages)) {
      Wait();
      g_split_frame = false;
    } else if (first == Word(base, kStages + 24)) {
      // (more than one pass of the scene: its stages run more than once, all on the main thread)
      if (Passes(ctx, base) == 1 && Split(ctx, base))
        return;
    } else if (g_split_frame && (first == Word(base, kStages + 208) + 1 || first == Word(base, kStages + 280) + 1)) {
      return;  // the drawing thread's
    }
  }
  if (ctx.r3.u32 == Word(base, kStages)) {
    ApplySettings(ctx, base);
    renut::gpu::DrawingBegins();
  }
  __imp__sub_829103C0(ctx, base);
}
#define FNXF_SPLIT_DRAWS(addr)            \
  extern "C" REX_FUNC(sub_##addr) {       \
    if (Skips(base))                      \
      return;                             \
    if (g_rex_split_waiter && !rex::split::Second(base)) \
      RexSplitJoin();                     \
    __imp__sub_##addr(ctx, base);         \
  }
FNXF_SPLIT_DRAWS(8290D5C0)
FNXF_SPLIT_DRAWS(8295E758)
FNXF_SPLIT_DRAWS(8290D5F8)
// The last of them. The flag ends here: a frame of the game can be without the runs A and B (sub_82910538 with its byte 40 set) and
// has these steps all the same; without this one's callback the update waits for ever (82257920).
extern "C" REX_FUNC(sub_8290D5F0) {
  if (Skips(base)) {
    g_split_frame = false;
    return;
  }
  if (g_rex_split_waiter && !rex::split::Second(base))
    RexSplitJoin();
  __imp__sub_8290D5F0(ctx, base);
}
// The join: the frame's end (and a function of the D3D device before it).
#define FNXF_SPLIT_JOINS(addr)            \
  extern "C" REX_FUNC(sub_##addr) {       \
    if (g_rex_split_waiter)               \
      RexSplitJoin();                     \
    __imp__sub_##addr(ctx, base);         \
  }
FNXF_SPLIT_JOINS(8290D618)
// The interface's films drawn by the update: it locks them all (+44), then comes to Direct3D and so to the join. With the films' locks held that
// could wait for ever: a loader has the interface's lock (825A5FA8) and wants a film's, the drawing wants the interface's (in the HUD's job).
// So the join comes first.
FNXF_SPLIT_JOINS(829181C8)
// The same for a part of an effect that gets or gives back what it draws with: under the effects' lock (828CEBF0) down to Direct3D, and the
// drawing of the effects takes that lock (829ED478). (The opening's fight with Bahamut stood still there.)
#define FNXF_SPLIT_JOINS_MAIN(addr)       \
  extern "C" REX_FUNC(sub_##addr) {       \
    REX_SPLIT_JOIN();                     \
    __imp__sub_##addr(ctx, base);         \
  }
FNXF_SPLIT_JOINS_MAIN(828E17E8)
FNXF_SPLIT_JOINS_MAIN(828E18C8)

extern "C" REX_FUNC(sub_82597430) {
  if (rex::split::Second(base))
    return;  // done by the main thread at the split
  __imp__sub_82597430(ctx, base);
}

// Should not happen (EffectTarget): an effect phase on the drawing thread. The effect workers are on the first window: so is the phase
// then, and the drawing's copy of the effects' memory is made anew after it.
extern "C" REX_FUNC(sub_828B9078) {
  if (!rex::split::Second(base)) {
    __imp__sub_828B9078(ctx, base);
    return;
  }
  static bool said = false;
  if (!said) {
    said = true;
    REXLOG_ERROR("[split] an effect phase on the drawing thread (called from {:08X})", uint32_t(ctx.lr));
  }
  uint8_t *const real = rex::split::Real(base);
  __imp__sub_828B9078(ctx, real);
  for (size_t i = 0; i < g_part_count; ++i)
    for (uint32_t p = uint32_t(g_parts[i].begin >> 12); p < uint32_t(g_parts[i].end >> 12); ++p)
      if (real[p] != 1 || real[p - 1] != 1)
        std::memcpy(base + (uint64_t(p) << 12), real + (uint64_t(p) << 12), 4096);
}

// One part of an effect drawn, then its mark cleared (g_cleared): as the game's function, the mark in the drawing's copy only.
extern "C" REX_FUNC(sub_828E0318) {
  if (!rex::split::Second(base)) {
    __imp__sub_828E0318(ctx, base);
    return;
  }
  const uint32_t part = ctx.r3.u32, kind = Word(base, part + 4);
  const uint32_t material = Word(base, kind + 8);  // (82C09C78)
  if (base[Word(base, kind) + 24] & 1) {
    const uint64_t sp = ctx.r1.u64;
    ctx.r1.u64 = sp - 112;
    ctx.r4.u64 = Word(base, Word(base, material) + 24);
    ctx.r3.u64 = Word(base, part);
    REX_CALL_INDIRECT_FUNC(Word(base, Word(base, material + 8) + 124));
    ctx.r1.u64 = sp;
    const uint32_t mark = Word(base, part) + 4;
    uint64_t before;
    std::memcpy(&before, base + (mark & ~7u), 8);
    base[mark + 1] &= uint8_t(~2u);
    g_cleared.push_back({mark, before});
  }
}
// An effect put into the list of those to draw (g_lists_made): as the game's function, its mark in both windows.
extern "C" REX_FUNC(sub_828DE6E0) {
  if (!rex::split::Second(base)) {
    __imp__sub_828DE6E0(ctx, base);
    return;
  }
  const uint64_t sp = ctx.r1.u64;
  const uint32_t effect = ctx.r3.u32, list = ctx.r4.u32, entry = effect + 384;
  ctx.r1.u64 = sp - 112;
  sub_828DFFF8(ctx, base);
  if (!(base[effect + 344] & 1)) {
    base[effect + 344] |= 2;
    uint8_t *const real = rex::split::Real(base);
    {
      const MarkLock lock;
      if (std::memcmp(real + effect, base + effect, 16) == 0)  // (it may be gone meanwhile)
        real[effect + 344] |= 2;
    }
    real[(effect + 344) >> 12] = 0;
    ctx.r3.u64 = entry;
    ctx.r4.u64 = list + 64;
    sub_828ED9E0(ctx, base);
    ctx.r3.u64 = list;
    ctx.r4.u64 = entry;
    sub_82985088(ctx, base);
  }
  ctx.r3.u64 = effect;
  sub_828E0028(ctx, base);
  ctx.r1.u64 = sp;
}
#define FNXF_SPLIT_LISTED(addr)           \
  extern "C" REX_FUNC(sub_##addr) {       \
    if (!rex::split::Second(base))        \
      WaitForLists();                     \
    __imp__sub_##addr(ctx, base);         \
  }
FNXF_SPLIT_LISTED(828DEB60)
FNXF_SPLIT_LISTED(828E4020)
#define FNXF_SPLIT_MARKS(addr)            \
  extern "C" REX_FUNC(sub_##addr) {       \
    if (rex::split::Second(base)) {       \
      __imp__sub_##addr(ctx, base);       \
      return;                             \
    }                                     \
    const MarkLock lock;                  \
    __imp__sub_##addr(ctx, base);         \
  }
FNXF_SPLIT_MARKS(828E0058)
FNXF_SPLIT_MARKS(828E3D38)
FNXF_SPLIT_MARKS(828DEA28)
// The update's marks, noted while the drawing runs.
extern "C" REX_FUNC(sub_828DE748) {
  const uint32_t effect = ctx.r3.u32;
  __imp__sub_828DE748(ctx, base);
  if (!g_rex_split_waiter)
    return;
  const auto parts = [&](uint32_t node) {
    for (uint32_t p = Word(base, node + 68); p; p = Word(base, p))
      NoteSet(Word(base, p - 24) + 4);
  };
  const uint32_t first = Word(base, effect + 436);
  if (!first)
    return;
  parts(first);
  for (uint32_t n = Word(base, first); n; n = Word(base, n))
    parts(n);
}
// The bounding box of an effect (r4, 32 bytes): the game's function makes it empty, then lets it grow part by part. The update may read
// the box meanwhile, so only the finished one goes to the first window: until then the drawing's copy differs from it on purpose, and a
// store reaches the first window only where the two were the same (rex/ppc/split.h).
extern "C" REX_FUNC(sub_82BF4738) {
  const uint32_t box = ctx.r4.u32 & ~15u;
  if (!rex::split::Second(base) || !rex::split::Private(box) || !rex::split::Private(box + 31)) {
    __imp__sub_82BF4738(ctx, base);
    return;
  }
  uint8_t *const mine = base + box;
  const uint8x16_t before[2] = {vld1q_u8(mine), vld1q_u8(mine + 16)};
  uint64_t held[4];
  std::memcpy(held, rex::split::Real(base) + box, 32);
  for (uint64_t &h : held)
    h = ~h;
  std::memcpy(mine, held, 32);
  __imp__sub_82BF4738(ctx, base);
  const uint8x16_t now[2] = {vld1q_u8(mine), vld1q_u8(mine + 16)};
  vst1q_u8(mine, before[0]);
  vst1q_u8(mine + 16, before[1]);
  rex::split::Store16(base, box, now[0]);
  rex::split::Store16(base, box + 16, now[1]);
}
// The layout of a widget (r3) and those below it: which flags the drawing's pass went through (ApplyHeld).
extern "C" REX_FUNC(sub_82590988) {
  const HeldScope held(base);
  if (rex::split::Second(base) && g_rex_split_held && rex::split::Private(ctx.r3.u32 + 228))
    g_flags.push_back(reinterpret_cast<uint64_t>(base) + ctx.r3.u32 + 228);
  __imp__sub_82590988(ctx, base);
}
#define FNXF_SPLIT_WIDGET(addr)           \
  extern "C" REX_FUNC(sub_##addr) {       \
    const HeldScope held(base);           \
    __imp__sub_##addr(ctx, base);         \
  }
FNXF_SPLIT_WIDGET(82591748)  // shows or hides (bit 1 of the flags), for the time of a drawing
// What a scene's objects are asked with (82986640, 82986838, 82980028, 82980218): its table (+264, 12 bytes each; the first who asks after a
// change sorts it where it lies: 8297EC60), what is found (+296, +264 without the tree: a vector that grows) and the search's own state. The drawing
// and the update ask the same scenes. With the drawing's stores let through where the two were the same, the first window got half of the one
// and half of the other: an object twice in the table (82985538 then goes round for ever), or a vector with the beginning of the drawing's new
// block and the end of its own old one. So on the drawing thread all of it stays in its copy (OwnScope), and a vector that has to grow there
// grows into room of the drawing's own: the block it has is the update's too.
struct OwnScope {
  uint64_t *const held = g_rex_split_held;
  OwnScope() { g_rex_split_held = reinterpret_cast<uint64_t *>(uintptr_t(1)); }
  ~OwnScope() { g_rex_split_held = held; }
};
#define FNXF_SPLIT_ASKS(addr)             \
  extern "C" REX_FUNC(sub_##addr) {       \
    if (!rex::split::Second(base)) {      \
      __imp__sub_##addr(ctx, base);       \
      return;                             \
    }                                     \
    const OwnScope own;                   \
    ++g_asks;                             \
    __imp__sub_##addr(ctx, base);         \
    --g_asks;                             \
  }
FNXF_SPLIT_ASKS(82986640)
FNXF_SPLIT_ASKS(82986838)
FNXF_SPLIT_ASKS(82980028)
FNXF_SPLIT_ASKS(82980218)
FNXF_SPLIT_ASKS(8297EC60)
// Which of a model's shapes an effect has now (+108), and its box with it (82BF4738): every user sets its own first. The effect workers and the update
// set theirs while the drawing runs: the drawing's stays in its copy.
extern "C" REX_FUNC(sub_82BF4258) {
  if (!rex::split::Second(base)) {
    __imp__sub_82BF4258(ctx, base);
    return;
  }
  const OwnScope own;
  __imp__sub_82BF4258(ctx, base);
}
// (vector of pointers, room for how many): its beginning, end and the end of its room
extern "C" REX_FUNC(sub_8297FBF8) {
  const uint32_t vector = ctx.r3.u32, most = ctx.r4.u32;
  if (!rex::split::Second(base) || !g_asks || !rex::split::Private(vector)) {
    __imp__sub_8297FBF8(ctx, base);
    return;
  }
  const uint32_t begin = Word(base, vector), bytes = Word(base, vector + 4) - begin;
  if ((Word(base, vector + 8) - begin) / 4 >= most)
    return;
  if (!g_room)
    g_room = rex::system::kernel_state()->memory()->SystemHeapAlloc(kRoomBytes);
  const uint32_t need = (most * 4 + 15) & ~15u;
  if (!g_room || most > kRoomBytes / 4 || g_room_used + need > kRoomBytes || bytes > need)
    rex::FatalError("the split: no room for the objects of a scene");
  const uint32_t block = g_room + g_room_used;
  g_room_used += need;
  if (begin)
    std::memcpy(base + block, base + begin, bytes);
  REX_STORE_U32_C(vector, block);
  REX_STORE_U32_C(vector + 4, block + bytes);
  REX_STORE_U32_C(vector + 8, block + need);
  std::memset(g_rex_split_first + (vector >> 12), 0, ((vector + 11) >> 12) - (vector >> 12) + 1);
}
// The game's heaps (a lock and lists both threads change): for the drawing thread too on the first window, never on its copy. A block it
// gets is brought into its copy as it is: what it writes there reaches the first window only where the two were the same.
void OnFirst(PPCFunc *function, PPCContext &ctx, uint8_t *base) {
  auto *const state = rex::runtime::ThreadState::Get();
  uint8_t *const window = std::exchange(state->window, nullptr);
  function(ctx, rex::split::Real(base));
  state->window = window;
}
void BringBlock(uint8_t *base, uint32_t block, uint32_t size) {
  // (with what lies before it: whoever frees a block takes its heap from the word there)
  constexpr uint32_t kBefore = 16;
  if (block && size && size <= 0x06000000u && rex::split::Private(block) && rex::split::Private(block - kBefore) &&
      rex::split::Private(block + size - 1))
    std::memcpy(base + block - kBefore, rex::split::Real(base) + block - kBefore, size + kBefore);
}
extern "C" REX_FUNC(sub_828A2B30) {  // (heap, size, how)
  if (!rex::split::Second(base)) {
    const uint64_t heap = ctx.r3.u64, bytes = ctx.r4.u64, how = ctx.r5.u64;
    __imp__sub_828A2B30(ctx, base);
    if (ctx.r3.u32 || !(g_keep_freed.load(std::memory_order_acquire) || g_freeing.load(std::memory_order_acquire)))
      return;
    // No room, and some is still kept for the drawing (KeepFreed): once more when it has been given back.
    const u64 until = armGetSystemTick() + armNsToTicks(200000000);
    while ((g_keep_freed.load(std::memory_order_acquire) || g_freeing.load(std::memory_order_acquire)) && armGetSystemTick() < until) {
      if (!g_busy.load(std::memory_order_acquire) && ctx.r13.u32 == g_rex_split_waiter)
        RexSplitJoin();
      svcSleepThread(200000);
    }
    ctx.r3.u64 = heap;
    ctx.r4.u64 = bytes;
    ctx.r5.u64 = how;
    __imp__sub_828A2B30(ctx, base);
    return;
  }
  const uint32_t size = ctx.r4.u32;
  OnFirst(__imp__sub_828A2B30, ctx, base);
  BringBlock(base, ctx.r3.u32, size);
}
extern "C" REX_FUNC(sub_828A29E0) {  // (heap, block)
  if (KeepFreed(ctx.r3.u32, ctx.r4.u32))
    return;
  if (!rex::split::Second(base)) {
    __imp__sub_828A29E0(ctx, base);
    return;
  }
  OnFirst(__imp__sub_828A29E0, ctx, base);
}
// A file asked for by its name (the HUD does while it draws): put into a list of all threads under a lock of its own. On the first
// window; the drawing's copy has it from the next split on.
extern "C" REX_FUNC(sub_8251CC60) {
  if (rex::split::Second(base))
    OnFirst(__imp__sub_8251CC60, ctx, base);
  else
    __imp__sub_8251CC60(ctx, base);
}
// The game's register of its blocks (82E6CFE0, lists of all threads under one lock) with what is taken and freed through it: as the heaps.
extern "C" REX_FUNC(sub_82517F68) {  // (heap, size, ..)
  if (!rex::split::Second(base)) {
    __imp__sub_82517F68(ctx, base);
    return;
  }
  const uint32_t size = ctx.r4.u32;
  OnFirst(__imp__sub_82517F68, ctx, base);
  if (ctx.r3.u32)
    BringBlock(base, ctx.r3.u32 - 16, size + 16);
}
#define FNXF_SPLIT_ON_FIRST(addr)         \
  extern "C" REX_FUNC(sub_##addr) {       \
    if (rex::split::Second(base))         \
      OnFirst(__imp__sub_##addr, ctx, base); \
    else                                  \
      __imp__sub_##addr(ctx, base);       \
  }
FNXF_SPLIT_ON_FIRST(82517DF0)  // (block)
// A file's name put together (the HUD asks for its pictures so, then 8251CC60) in a buffer from a pool of all threads, given back at the end.
FNXF_SPLIT_ON_FIRST(8255D940)
// (NoteSetting) (the object, the value or none)
#define FNXF_SPLIT_SETTING(addr, size)    \
  extern "C" REX_FUNC(sub_##addr) {       \
    if (rex::split::Second(base))         \
      NoteSetting(__imp__sub_##addr, ctx, base, size); \
    else {                                \
      NoteUpdateSet(__imp__sub_##addr, ctx.r3.u32); \
      __imp__sub_##addr(ctx, base);       \
    }                                     \
  }
FNXF_SPLIT_SETTING(827CD6F0, 28)
FNXF_SPLIT_SETTING(827CDC00, 8)
FNXF_SPLIT_SETTING(827CE440, 176)
FNXF_SPLIT_SETTING(827CE5D0, 48)
extern "C" REX_FUNC(sub_828A2A88) {  // (heap, block)
  if (rex::split::Second(base))
    OnFirst(__imp__sub_828A2A88, ctx, base);
  else
    __imp__sub_828A2A88(ctx, base);
}
// The game's pools of blocks it can move (textures and render targets: the heaps with the tables 8215DD40 and 8215DE70). Each block has a list of its
// owners, who are told its new address (828A3C98), and its entries come from lists of all threads. Seen in FNXF XIII (2027-01-01), whose pools are the
// same: a job of the drawing gave a block back and became the owner of another on its copy of those lists, which was old where a block had been given
// out again since the split; it put the first window's out of order, and the next move called an owner that was none. Every function here takes the
// pool's own lock: on the first window.
enum class Brings { kNothing, kOwner, kBlock, kPart };  // what it gives back, which the drawing's copy needs as it is
void BringMovable(uint8_t *base, uint32_t info, uint32_t size, int depth) {
  const uint8_t *const real = rex::split::Real(base);
  BringBlock(base, info, size);
  if (depth == 0 || !rex::split::Private(info) || !rex::split::Private(info + size - 1))
    return;
  // (the block it is a part of: by its table, at + 0 or + 4)
  for (const uint32_t at : {40u, 44u, 48u}) {
    const uint32_t other = Word(real, info + at);
    if ((other & 3) || other == info || other == info + 4 || !rex::split::Private(other))
      continue;
    const uint32_t table = Word(real, other);
    if (table == 0x8215DD28u)
      BringMovable(base, other, 80, depth - 1);
    else if (table == 0x8215DCF4u)
      BringMovable(base, other - 4, 80, depth - 1);
  }
}
void Movable(PPCFunc *function, PPCContext &ctx, uint8_t *base, Brings brings) {
  if (!rex::split::Second(base)) {
    function(ctx, base);
    return;
  }
  OnFirst(function, ctx, base);
  const uint32_t given = ctx.r3.u32;
  if (!given || brings == Brings::kNothing)
    return;
  if (brings == Brings::kOwner)
    BringBlock(base, given, 20);
  else
    BringMovable(base, given - 4, brings == Brings::kPart ? 60 : 80, 2);
}
#define FNXF_SPLIT_MOVABLE(addr, brings)  \
  REX_EXTERN(__imp__sub_##addr);          \
  extern "C" REX_FUNC(sub_##addr) { Movable(__imp__sub_##addr, ctx, base, Brings::brings); }
FNXF_SPLIT_MOVABLE(828A4160, kNothing)
FNXF_SPLIT_MOVABLE(828A41F0, kNothing)
FNXF_SPLIT_MOVABLE(828A4398, kNothing)
FNXF_SPLIT_MOVABLE(828A4550, kNothing)
FNXF_SPLIT_MOVABLE(828A4990, kNothing)
FNXF_SPLIT_MOVABLE(828A5760, kNothing)
FNXF_SPLIT_MOVABLE(828A56E8, kNothing)
FNXF_SPLIT_MOVABLE(828A5678, kNothing)
FNXF_SPLIT_MOVABLE(828A5F60, kNothing)
FNXF_SPLIT_MOVABLE(828A61F8, kNothing)
FNXF_SPLIT_MOVABLE(828A62E0, kNothing)
FNXF_SPLIT_MOVABLE(828A4468, kOwner)
FNXF_SPLIT_MOVABLE(828A4270, kBlock)
FNXF_SPLIT_MOVABLE(828A5B80, kBlock)
FNXF_SPLIT_MOVABLE(828A6840, kBlock)
FNXF_SPLIT_MOVABLE(828A6468, kPart)
#endif
