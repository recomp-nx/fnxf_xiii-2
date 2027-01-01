// Native replacement for the game's spin barrier (vfx-qix-effect workers).
//
// fnxf_xiii_2 (2026-11-10): FF XIII-2's are sub_828B8298 / sub_828B8310: FF XIII's sub_8274AFC0 /
// sub_8274B028 instruction for instruction (the barrier word for word; the arm's return paths laid out twice). The console's CPU profile at the title screen (4-5 fps, the loading
// screens the same) had the four vfx-qix-effect threads spending most of their samples in them.
//
// sub_828B8298(obj, n) arms the barrier: the first arriver (CAS obj+48 0 -> 1)
// stores the participant count n at obj+32 and returns 1, the others wait for
// obj+32 to become non-zero and return 0.
// sub_828B8310(obj, n) is the barrier itself: every participant decrements
// obj+32; the last one (old value 1) adds n-1 to obj+36, waits for it to reach
// 0 and clears obj+48; the others wait for obj+32 to reach 0, then decrement
// obj+36.
//
// On the 360 this busy-waits on 6 hardware threads. On the Switch the four
// workers share 3 cores, so the spinners burn whole time slices waiting for a
// worker that is not even scheduled (~250% CPU in the main menu, 14 fps), and
// every lwarx/stwcx. pair also takes the global critical-region mutex.
// Here the same counters are updated with host atomics (the lwarx/stwcx. loops
// elsewhere still work against them: they are a CAS on the same word) and the
// waits block in the kernel's address arbiter after a short spin.

#include <rex/hook.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <thread>

#ifdef __SWITCH__
#include <switch.h>
#endif

REX_EXTERN(__imp__sub_828B8298);
REX_EXTERN(__imp__sub_828B8310);

#if defined(__aarch64__)
// cpu/fnxf_xiii_2_sync_diag.cpp (fnxf_xiii_2_diag_sync_waits, 2026-10-25): the waits below, timed when it is on.
bool FnxfXiii2SyncDiagOn();
void FnxfXiii2SyncDiagSpin(uint32_t lr, uint64_t ns);
#define FNXF_XIII_2_SPIN_DIAG 1
#endif

namespace {

using Word = std::atomic<uint32_t>;

#if FNXF_XIII_2_SPIN_DIAG
struct SpinTimer {
  uint32_t lr;
  int64_t t0;
  explicit SpinTimer(uint32_t l) : lr(l), t0(FnxfXiii2SyncDiagOn() ? Now() : 0) {}
  ~SpinTimer() {
    if (t0)
      FnxfXiii2SyncDiagSpin(lr, uint64_t(Now() - t0));
  }
  static int64_t Now() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
  }
};
#define SPIN_TIMED(ctx) SpinTimer spin_timer_(uint32_t((ctx).lr))
#else
#define SPIN_TIMED(ctx)
#endif

inline Word& At(uint8_t* base, uint32_t ea) {
  uint32_t off = 0;
#if REX_PLATFORM_WIN32 || (REX_PLATFORM_MAC && REX_ARCH_ARM64)
  if (ea >= 0xE0000000u) off = 0x1000u;
#endif
  return *reinterpret_cast<Word*>(base + ea + off);
}

inline uint32_t Load(Word& w) { return __builtin_bswap32(w.load(std::memory_order_acquire)); }

// Adds d to the big-endian word; returns the old value (host order).
inline uint32_t FetchAdd(Word& w, uint32_t d) {
  uint32_t raw = w.load(std::memory_order_relaxed);
  while (!w.compare_exchange_weak(raw, __builtin_bswap32(__builtin_bswap32(raw) + d),
                                  std::memory_order_seq_cst, std::memory_order_relaxed)) {
  }
  return __builtin_bswap32(raw);
}

inline void Wake(Word& w) {
#ifdef __SWITCH__
  svcSignalToAddress(&w, SignalType_Signal, 0, -1);
#else
  (void)w;
#endif
}

inline void Relax() {
#if defined(__aarch64__)
  asm volatile("yield");
#elif defined(__x86_64__) || defined(__i386__)
  __builtin_ia32_pause();
#endif
}

// Waits while keep(value) holds.
template <typename Keep>
inline void WaitWhile(Word& w, Keep keep) {
  for (int i = 0; i < 64; ++i) {
    if (!keep(Load(w))) return;
    Relax();
  }
  for (;;) {
    const uint32_t raw = w.load(std::memory_order_acquire);
    if (!keep(__builtin_bswap32(raw))) return;
#ifdef __SWITCH__
    // Returns at once if the word already changed, so no wake is lost. The
    // 1 ms timeout only matters if guest code we do not replace writes it.
    svcWaitForAddress(&w, ArbitrationType_WaitIfEqual, static_cast<int32_t>(raw), 1000000);
#else
    std::this_thread::yield();
#endif
  }
}

}  // namespace

// Arm: returns 1 to the first arriver.
REX_HOOK_RAW(sub_828B8298) {
  const uint32_t obj = ctx.r3.u32;
  const uint32_t n = ctx.r4.u32;
  SPIN_TIMED(ctx);
  Word& armed = At(base, obj + 48);
  Word& count = At(base, obj + 32);
  std::atomic_thread_fence(std::memory_order_seq_cst);

  uint32_t expected = 0;
  if (armed.compare_exchange_strong(expected, __builtin_bswap32(1u), std::memory_order_seq_cst)) {
    count.store(__builtin_bswap32(n), std::memory_order_seq_cst);
    Wake(count);
    ctx.r3.u64 = 1;
  } else {
    WaitWhile(count, [](uint32_t v) { return v == 0; });
    ctx.r3.u64 = 0;
  }
  std::atomic_thread_fence(std::memory_order_seq_cst);
}

// Barrier.
REX_HOOK_RAW(sub_828B8310) {
  const uint32_t obj = ctx.r3.u32;
  const uint32_t n = ctx.r4.u32;
  SPIN_TIMED(ctx);
  Word& count = At(base, obj + 32);
  Word& leave = At(base, obj + 36);
  Word& armed = At(base, obj + 48);
  std::atomic_thread_fence(std::memory_order_seq_cst);

  if (FetchAdd(count, 0xFFFFFFFFu) == 1) {
    // Last arriver: release the others, wait until they have all left.
    Wake(count);
    FetchAdd(leave, n - 1);
    WaitWhile(leave, [](uint32_t v) { return v != 0; });
    armed.store(0, std::memory_order_seq_cst);
  } else {
    WaitWhile(count, [](uint32_t v) { return v != 0; });
    if (FetchAdd(leave, 0xFFFFFFFFu) == 1) Wake(leave);
  }
  std::atomic_thread_fence(std::memory_order_seq_cst);
}

// fnxf_xiii_2 (2026-11-10): REX_SPIN_YIELD() (tools/spin_yields.py): the head of a listed guest polling loop gives its
// core to any other thread before it reads again (app/spin_yields.txt: the vfx-qix-effect workers' waits on their
// barrier inside sub_828BADA0 held the cores the main and render threads needed: the title screen at 17-18 fps; those
// sleep now, below).
extern "C" void RexSpinYield() {
#ifdef __SWITCH__
  svcSleepThread(-2);  // YieldType_ToAnyThread
#else
  std::this_thread::yield();
#endif
}

// fnxf_xiii_2 (2026-12-31, from fnxf_xiii_lr): tools/spin_waits.py puts the first at the head of the loops of app/spin_waits.txt (the same workers' waits for
// the count inside sub_828BADA0), the second after sub_828BADA0's own stores to such a word. The thread sleeps until the word is not 0; the 1 ms
// time-out of WaitWhile covers any other writer.
extern "C" void RexWaitWhileZero(uint8_t *base, uint32_t ea) {
  WaitWhile(At(base, ea), [](uint32_t v) { return v == 0; });
}
extern "C" void RexWakeAddress(uint8_t *base, uint32_t ea) { Wake(At(base, ea)); }
