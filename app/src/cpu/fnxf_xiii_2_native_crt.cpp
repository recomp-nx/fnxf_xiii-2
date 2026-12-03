// fnxf_xiii_2 (2026-10-23): the game's C runtime memory and string functions as the host C library's (fnxf_xiii_2_native_crt.h).
//
// Found and proven on the PC (the harness in the notes: each recompiled function against each C library function over
// 400 random inputs, r3 and a whole 1 MB arena compared; then these overrides themselves against the originals, with
// overlapping ranges and every byte value):
//   sub_82B50230  memcpy   (926 call sites)       sub_82B4F5C0  memset   (620)
//   sub_82B506B8  memcpy   (57)                   sub_82B51A00  memmove  (45)
//   sub_82B628D8  memcpy   (4)                    sub_82B62988  memcpy   (3)
//   sub_82B62A38  memcpy   (6)                    sub_82B4F878  strncpy  (39)
//   sub_82B4EF10  strchr   (21)                   sub_82B4F8D8  strstr   (47)
// sub_82B62A38 is the 360's large-copy dispatcher (XMemCpy's pattern): under 256 bytes sub_82B50230, else by the
// destination page's protection (MmQueryAddressProtect: write-combined) sub_82B628D8 or sub_82B62988, all three copies;
// on the Switch guest memory is plain RAM, the choice was only the 360's speed. strchr is the game's, not C's: it
// compares the whole 32-bit c (fnxf_xiii_2_native_crt.h CallStrchr). The PC check of the overrides: 3000 trials each, with
// overlaps (forward copies go to the original), exactly adjacent ranges, n = 0, pointers above 0x80000000, any c.
// Every call site was checked: none reads a volatile register (r0, r4-r12, ctr, cr0/1/5-7) after the call, which the
// native versions leave as they were (the PowerPC ABI's rule, here checked rather than assumed). Guest memory on the
// Switch is one plain block (REX_PHYS_HOST_OFFSET 0); its only unmapped pages are the GPU and XMA register windows,
// which the game reaches with no copies (0 MMIO faults in the logs), and first-touch commits retry any instruction.
// 2026-11-06: and the game's memmove sub_82729978 (its pieces as long as the overlap's distance), hooked in
// cpu/fnxf_xiii_2_mover_diag.cpp (CallMemmove), behind this same cvar.
// fnxf_xiii_2_native_crt off: the game's own functions, as before.
// fnxf_xiii_2 (2026-11-10): FF XIII-2's (tools/match_functions.py, then the instructions compared): memcpy sub_82B50230,
// memset sub_82B4F5C0, memmove sub_82B51A00, strchr sub_82B4EF10, strstr sub_82B4F8D8, the large-copy dispatcher
// sub_82B62A38: the same code as FF XIII's; its two page-type copies sub_82B628D8 / sub_82B62988: the same
// instructions; memcpy sub_82B506B8: the same less one unused neg; strncpy sub_82B4F878: the same steps (the source
// byte read through an index instead of lbzu; the same zero padding). The call counts above are FF XIII's.
#include "fnxf_xiii_2_native_crt.h"

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>

#include <atomic>
REXCVAR_DECLARE(bool, log_diagnostics);  // fnxf_xiii_2 (2026-10-25): sdk/src/system/xobject.cpp

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_native_crt, true, "fnxf_xiii_2",
                    "The game's memcpy / memset / memmove / strncpy / strchr / strstr done by the host C library "
                    "instead of the game's own recompiled ones")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace {
std::atomic<bool> g_logged{false};
void LogOnce() {
  if (!g_logged.load(std::memory_order_relaxed) && !g_logged.exchange(true))
    if (REXCVAR_GET(log_diagnostics)) REXLOG_INFO("[crt] native: memcpy x5, memmove, memset, strncpy, strchr, strstr (fnxf_xiii_2_native_crt)");
}
}  // namespace

#define FNXF_XIII_2_NATIVE_CRT(addr, call)                                     \
  REX_EXTERN(__imp__sub_##addr);                                          \
  extern "C" REX_FUNC(sub_##addr) {                                       \
    if (REXCVAR_GET(fnxf_xiii_2_native_crt) && fnxf_xiii_2::native_crt::call(ctx, base)) { \
      LogOnce();                                                          \
      return;                                                             \
    }                                                                     \
    __imp__sub_##addr(ctx, base);                                         \
  }

FNXF_XIII_2_NATIVE_CRT(82B50230, CallMemcpy)
FNXF_XIII_2_NATIVE_CRT(82B506B8, CallMemcpy)
FNXF_XIII_2_NATIVE_CRT(82B628D8, CallMemcpy)
FNXF_XIII_2_NATIVE_CRT(82B62988, CallMemcpy)
FNXF_XIII_2_NATIVE_CRT(82B62A38, CallMemcpy)
FNXF_XIII_2_NATIVE_CRT(82B51A00, CallMemmove)
FNXF_XIII_2_NATIVE_CRT(82B4F5C0, CallMemset)
FNXF_XIII_2_NATIVE_CRT(82B4F878, CallStrncpy)
FNXF_XIII_2_NATIVE_CRT(82B4EF10, CallStrchr)
FNXF_XIII_2_NATIVE_CRT(82B4F8D8, CallStrstr)
