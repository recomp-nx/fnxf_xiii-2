// fnxf_xiii_2 (2026-11-11): the menus' store and network entries left out (title menu, settings).
//
// Diagnostics (from FNXF XIII-LR's): fnxf_xiii_2_diag_text_keys logs each text key looked up (sub_825B9848, its hook in
// fnxf_xiii_2_switch_texts.cpp) with the guest call chain (lr, then [back chain - 8] up the frames);
// fnxf_xiii_2_diag_script_calls logs the event scripts' method calls (the VM's resolution sub_828261B0), the first
// three of each class.method.
#include <rex/cvar.h>
#include <rex/once.h>  // fnxf_xiii_2 (2026-12-28, from mf2_nx)
#include <rex/hook.h>
#include <rex/logging.h>

#include <fmt/format.h>

#include <atomic>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_diag_text_keys, false, "Game/Diagnostics",
                    "Log each text key the game looks up, with the guest call chain (once for each)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(fnxf_xiii_2_diag_script_calls, false, "Game/Diagnostics",
                    "Log the event scripts' method calls (the first three of each)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace {
inline uint32_t Load32(const uint8_t *base, uint32_t ea) {
  uint32_t v;
  std::memcpy(&v, base + ea, 4);
  return __builtin_bswap32(v);
}
bool GuestPointer(uint32_t ea) { return ea >= 0x40000000u && ea < 0xA0000000u; }
bool CodePointer(uint32_t ea) { return ea >= 0x82000000u && ea < 0x82F00000u; }
bool ImagePointer(uint32_t ea) { return ea >= 0x82000000u && ea < 0x83000000u; }

std::string GuestString(const uint8_t *base, uint32_t ea) {
  if (!GuestPointer(ea) && !ImagePointer(ea))
    return "?";
  const char *s = reinterpret_cast<const char *>(base + ea);
  return std::string(s, strnlen(s, 64));
}

void NoteKey(const uint8_t *base, uint32_t key, uint32_t lr, uint32_t sp) {
  if (!key || !(GuestPointer(key) || ImagePointer(key)))
    return;
  std::string line = fmt::format("[keys] {} <- {:08X}", GuestString(base, key), lr);
  uint32_t f = sp;
  for (int i = 0; i < 6; ++i) {
    if (!GuestPointer(f))
      break;
    const uint32_t up = Load32(base, f);
    if (!up || up <= f || up - f > 0x100000u)
      break;
    const uint32_t ra = Load32(base, up - 8);
    if (!CodePointer(ra))
      break;
    line += fmt::format(" < {:08X}", ra);
    f = up;
  }
  static std::mutex m;
  static std::unordered_set<std::string> seen;
  std::lock_guard<std::mutex> lock(m);
  if (seen.size() >= 4000 || !seen.insert(line).second)
    return;
  REXLOG_INFO("{}", line);
}
}  // namespace

namespace fnxf_xiii_2 {
void NoteTextLookup(const uint8_t *base, uint32_t key, uint32_t lr, uint32_t sp) {
  static std::atomic<int8_t> diag_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool diag = rex::OnceFlag(diag_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_diag_text_keys)); });
  if (diag)
    NoteKey(base, key, lr, sp);
}
}  // namespace fnxf_xiii_2

REX_EXTERN(__imp__sub_828261B0);

extern "C" REX_FUNC(sub_828261B0) {
  static std::atomic<int8_t> diag_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool diag = rex::OnceFlag(diag_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_diag_script_calls)); });
  const uint32_t out = ctx.r5.u32;
  __imp__sub_828261B0(ctx, base);
  if (!diag || !ctx.r3.u32 || !out)
    return;
  const uint32_t method = ctx.r3.u32, cls = Load32(base, out);
  if (!GuestPointer(cls) || !GuestPointer(method))
    return;
  const uint32_t index = uint32_t(base[method + 2]) << 8 | base[method + 3];
  const uint32_t count = uint32_t(base[cls + 8]) << 8 | base[cls + 9];
  std::string name = "?";
  if (index < count) {
    const uint32_t entry = Load32(base, cls + 0x18) + index * 16;
    if (GuestPointer(entry) && base[entry] == 1)
      name = GuestString(base, Load32(base, entry + 12));
  }
  const std::string line =
      fmt::format("[script] {}.{}{}", GuestString(base, Load32(base, cls + 0x20)), name,
                  Load32(base, method + 12) ? fmt::format(" native {:08X}", Load32(base, method + 12)) : std::string());
  static std::mutex m;
  static std::unordered_map<std::string, int> seen;
  static uint32_t lines = 0;
  std::lock_guard<std::mutex> lock(m);
  if (lines >= 30000 || ++seen[line] > 3)
    return;
  ++lines;
  REXLOG_INFO("{}", line);
}

// The title menu: sub_826CAC20(menu, list) shows a list's entries; list 0 is the main one: the 1st child of the
// menu's root ([[menu+0x44]+0x14], linked by +0x20), 7 entries. An entry with bit 2 in its +0xE4 is hidden, left out
// of the layout (from the bottom up, 0x1E apart) and skipped by the cursor; the function only ever sets the bit for
// main entries (the one for Continue it may clear) before it lays them out. Seen (fnxf_xiii_2_124.log): #0 New Game,
// #1 Continue, #2 Downloadable Content, #3 Beginner's Primer, #4 Extras, #5 Settings shown, #6 hidden. #2 and #4
// get the bit before the call, so the layout closes up around them.
REXCVAR_DEFINE_BOOL(fnxf_xiii_2_title_menu_trim, true, "Game/Enhancements",
                    "The title menu shows no Downloadable Content and no Extras")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

REX_EXTERN(__imp__sub_826CAC20);

extern "C" REX_FUNC(sub_826CAC20) {
  const uint32_t menu = ctx.r3.u32, level = ctx.r4.u32;
  static std::atomic<int8_t> trim_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool trim = rex::OnceFlag(trim_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_title_menu_trim)); });
  if (trim && level == 0) {
    const uint32_t root = Load32(base, menu + 0x44);
    const uint32_t list = GuestPointer(root) ? Load32(base, root + 0x14) : 0;
    uint32_t entries[8] = {}, n = 0;
    if (GuestPointer(list))
      for (uint32_t e = Load32(base, list + 0x14); GuestPointer(e) && n < 8; e = Load32(base, e + 0x20))
        entries[n++] = e;
    if (n == 7) {
      for (const uint32_t i : {2u, 4u}) {
        const uint32_t be = __builtin_bswap32(Load32(base, entries[i] + 0xE4) | 2u);
        std::memcpy(base + entries[i] + 0xE4, &be, 4);
      }
      static std::atomic<bool> logged{false};
      if (!logged.exchange(true))
        REXLOG_INFO("[menus] title menu: Downloadable Content and Extras hidden (fnxf_xiii_2_title_menu_trim)");
    }
  }
  __imp__sub_826CAC20(ctx, base);
}

// The settings menu's entries: sub_82625AD0(menu) keeps the allowed candidates (the table at 0x820BF8E0), each entry's
// id at menu+4*k, its value (sub_825BE160(id)) at menu+0x44+4*k, their count at menu+0x88. The label is "$f_con_NN",
// NN from the table at 0x820BF398: id 15 "SNS posting" (48). It is taken out of the list, so it is neither shown nor
// changed (it stays off).
REXCVAR_DEFINE_BOOL(fnxf_xiii_2_settings_menu_trim, true, "Game/Enhancements",
                    "The settings menu shows no SNS posting (it stays off)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

REX_EXTERN(__imp__sub_82625AD0);

extern "C" REX_FUNC(sub_82625AD0) {
  const uint32_t menu = ctx.r3.u32;
  __imp__sub_82625AD0(ctx, base);
  static std::atomic<int8_t> trim_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool trim = rex::OnceFlag(trim_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_settings_menu_trim)); });
  if (!trim || !GuestPointer(menu))
    return;
  const uint32_t count = Load32(base, menu + 0x88);
  if (count > 0x10)
    return;
  auto store = [&](uint32_t ea, uint32_t v) {
    const uint32_t be = __builtin_bswap32(v);
    std::memcpy(base + ea, &be, 4);
  };
  uint32_t kept = 0;
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t id = Load32(base, menu + 4 * i), value = Load32(base, menu + 0x44 + 4 * i);
    if (id == 15)
      continue;
    store(menu + 4 * kept, id);
    store(menu + 0x44 + 4 * kept, value);
    ++kept;
  }
  store(menu + 0x88, kept);
  static std::atomic<bool> logged{false};
  if (kept != count && !logged.exchange(true))
    REXLOG_INFO("[menus] settings: SNS posting left out, {} of {} (fnxf_xiii_2_settings_menu_trim)", kept, count);
}
