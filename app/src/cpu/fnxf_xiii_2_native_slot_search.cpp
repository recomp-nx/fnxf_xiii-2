// fnxf_xiii_2 (2026-11-18, fnxf_xiii_2_native_slot_search): sub_826AE278(obj) walks the 300 pointers at obj + 2888 and
// returns the first index whose slot is in use (virtual function 29, sub_82701FF8: "[slot + 256] is not -1") and has
// [slot + 256] == 0, else -1. The census of 2026-11-18 (docs/diagnostic-runs-2026-11-18.md, R4): 372 calls a frame
// on the main thread, about 34 slots each: 12,800 virtual calls a frame, 13.3 % of all the game's indirect calls,
// for two loads a slot. Here the loop reads [slot + 256] itself while the slot's function 29 is sub_82701FF8 (the
// only target the census saw); any other function there and the game's own loop runs instead. Same result.
#include <rex/cvar.h>
#include <rex/once.h>  // fnxf_xiii_2 (2026-12-28, from mf2_nx)
#include <rex/hook.h>

#include <atomic>
#include <cstdint>

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_native_slot_search, true, "fnxf_xiii_2",
                    "sub_826AE278's search over 300 slots without its virtual call a slot (12,800 a frame). Same result")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

// The in-run A/B (target 22) switches this off for its "off" half.
std::atomic<bool> g_fnxf_xiii_2_slot_search_ab_off{false};

REX_EXTERN(__imp__sub_826AE278);

namespace {
inline uint32_t Load(const uint8_t *base, uint32_t address) {
  return __builtin_bswap32(*reinterpret_cast<const uint32_t *>(base + address));
}
}  // namespace

extern "C" REX_FUNC(sub_826AE278) {
  static std::atomic<int8_t> on_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool on = rex::OnceFlag(on_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_native_slot_search)); });
  if (!on || g_fnxf_xiii_2_slot_search_ab_off.load(std::memory_order_relaxed)) {
    __imp__sub_826AE278(ctx, base);
    return;
  }
  const uint32_t slots = ctx.r3.u32 + 2888;
  for (uint32_t i = 0; i < 300; ++i) {
    const uint32_t slot = Load(base, slots + 4 * i);
    if (!slot)
      continue;
    if (Load(base, Load(base, slot) + 116) != 0x82701FF8u) [[unlikely]] {
      __imp__sub_826AE278(ctx, base);  // another class in the list: the game's loop (r3 is still the object)
      return;
    }
    const uint32_t value = Load(base, slot + 256);
    if (value == 0xFFFFFFFFu)
      continue;
    if (value == 0) {
      ctx.r3.u64 = i;
      return;
    }
  }
  ctx.r3.s64 = -1;
}
