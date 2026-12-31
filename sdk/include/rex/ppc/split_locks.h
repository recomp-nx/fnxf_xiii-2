// fnxf_xiii_2 (2026-12-31): the game's locks between the two halves of a split frame (rex/ppc/split.h).
//
// To the game the drawing and the update are one thread: a lock of the one never keeps the other out, and may be entered again. As two threads
// they could wait for each other for ever: the update holds the effects' lock and comes to Direct3D, where it waits for the drawing (the
// join); the drawing wants that lock. So:
// - The drawing thread does not sleep on a lock. Where the main thread has the lock and stands in the join, it goes through as the same thread would
//   (the lock stays the main thread's; it does not move before the drawing is done).
// - The main thread, kept waiting by any lock while the drawing runs, goes to the join after kSplitLockWaitNs.
#pragma once

#include <cstdint>

#if defined(__SWITCH__)
extern "C" {
extern volatile uint32_t g_rex_split_parked;  // the main thread's handle while it stands in the join, else 0
extern volatile uint32_t g_rex_split_wants;   // how many of the two wait for a lock
// 1: the drawing thread; 2: the main thread while the drawing runs; 0: any other.
int RexSplitRole(void) noexcept;
// Until a lock is given back or the main thread comes to the join; 200 us at most.
void RexSplitWantWait(void) noexcept;
void RexSplitFreed(void) noexcept;
void RexSplitJoin(void) noexcept;
}
namespace rex::split {
constexpr uint64_t kSplitLockWaitNs = 2000000;
// After a lock was given back, by any thread.
[[gnu::always_inline]] inline void LockFreed() noexcept {
  if (__builtin_expect(g_rex_split_wants != 0, 0))
    RexSplitFreed();
}
}  // namespace rex::split
#endif
