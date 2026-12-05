// fnxf_xiii_2: an Xbox 360 game on the ReXGlue SDK, with reNut's Direct3D-level renderer
// (renut_engine/gpu, from fnxf_xiii_2 / reNut by masterspike52) as the alternative to the SDK's emulated Xenos GPU.
//
//   fnxf_xiii_2_renderer = "native"  the SDK's GPU emulation (rexgpu-xenos: D3D12 / Vulkan on the PC) - the reference
//   fnxf_xiii_2_renderer = "renut"   Renut's renderer through plume (Vulkan on the PC, deko3d on the Switch)
#pragma once

#include <rex/filesystem.h>
#include <rex/platform.h>
#include <rex/rex_app.h>
#include <rex/ui/window.h>

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <system_error>

#include <rex/cvar.h>
#include <rex/logging.h>  // fnxf_xiii_2 (2026-12-01): the common pool's line
REXCVAR_DECLARE(bool, log_diagnostics);  // fnxf_xiii_2 (2026-10-26): sdk/src/system/xobject.cpp
REXCVAR_DECLARE(std::string, content_alternate_roots);  // fnxf_xiii_2 (2026-11-10): sdk/src/system/xam/content_manager.cpp
REXCVAR_DECLARE(int32_t, fnxf_xiii_2_diag_prepass_recompile_one_in);  // fnxf_xiii_2 (2026-12-02): nx_shaders/shader_prepass_switch.cpp
#if REX_PLATFORM_SWITCH
extern "C" void RexSwitchStackWatermarks(bool on);  // fnxf_xiii_2 (2026-10-26): sdk/src/core/threading_posix.cpp
extern "C" void RexSwitchPerfAsyncPresentHold(int hold);  // fnxf_xiii_2 (2026-12-02): sdk/src/ui/switch_perf.cpp
#endif

#include "cpu/fnxf_xiii_2_enhancements.h"
#include "fnxf_xiii_2_romfs.h"  // fnxf_xiii_2 (2026-11-09): Preload
#include "cpu/fnxf_xiii_2_glyphs.h"  // fnxf_xiii_2 (2026-10-25): GlyphsInit
#if REX_PLATFORM_SWITCH && FNXF_XIII_2_RENUT_RENDERER
namespace fnxf_xiii_2 {
void TicWidthTest();  // fnxf_xiii_2 (2026-11-19): renut_engine/gpu/fnxf_xiii_2_tic_width_test.cpp
}
#endif
namespace fnxf_xiii_2::small_alloc {
void Enable();  // fnxf_xiii_2 (2026-11-19): cpu/fnxf_xiii_2_small_alloc.cpp, once the config is loaded
}
#include "cpu/fnxf_xiii_2_handheld_gpu.h"  // fnxf_xiii_2 (2026-10-25): HandheldGpuInit
#include "cpu/fnxf_xiii_2_texts.h"  // fnxf_xiii_2 (2026-10-25): TextsInit
#include "cpu/fnxf_xiii_2_images.h"  // fnxf_xiii_2 (2026-10-25): ImagesInit
#include "cpu/fnxf_xiii_2_layouts.h"  // fnxf_xiii_2 (2026-10-25): LayoutsInit
#include "cpu/fnxf_xiii_2_switch_buttons.h"  // fnxf_xiii_2 (2026-10-25): SwitchButtonsInit
#include "cpu/fnxf_xiii_2_texture_sources.h"
#include "profiler/profiler.h"
#include "pgo_switch.h"
#if FNXF_XIII_2_RENUT_RENDERER
#include "renut_engine/gpu/fnxf_xiii_2_renut_select.h"
#include "renut_engine/gpu/overlay/app_integration.h"
#if REX_PLATFORM_SWITCH
#include "renut_engine/gpu/nx_shaders/shader_prepass_switch.h"
#include "renut_engine/gpu/nx_shaders/boot_menu_switch.h"
#include "renut_engine/gpu/nx_shaders/thread_alloc.h"  // fnxf_xiii_2 (2026-10-26): HeapSitesEnable
#include "renut_engine/gpu/backend/memory_report.h"  // fnxf_xiii_2 (2026-12-02): LogHeapMap
#include "cpu/fnxf_xiii_2_lang_pack.h"  // fnxf_xiii_2 (2026-12-02): CloseLangPack
#endif
#endif

class FnxfXiii2App : public rex::ReXApp {
 public:
  using rex::ReXApp::ReXApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(rex::ui::WindowedAppContext& ctx) {
    return std::unique_ptr<FnxfXiii2App>(new FnxfXiii2App(ctx, "fnxf_xiii_2", PPCImageConfig));
  }

  void OnPreSetup(rex::RuntimeConfig& config) override {
    fnxf_xiii_2::romfs::Preload();  // fnxf_xiii_2 (2026-11-09): the NRO's romfs into RAM, the NRO file closed
#if REX_PLATFORM_SWITCH && FNXF_XIII_2_RENUT_RENDERER
    // fnxf_xiii_2 (2026-10-26): the memory report's heap sites (renut::nxs::HeapSitesReport), from here on: before the
    // shader store, the DKSH cache and the rest of the start-up's big blocks.
    if (REXCVAR_GET(log_diagnostics)) {
      renut::nxs::HeapSitesEnable();
      RexSwitchStackWatermarks(true);  // fnxf_xiii_2 (2026-10-26): the report's host stack depths
    }
#endif
#if FNXF_XIII_2_PGO_GENERATE
    fnxf_xiii_2::StartPgoDumper();
#endif
    fnxf_xiii_2::ApplyMasterSwitches();
    fnxf_xiii_2::HandheldGpuInit();  // fnxf_xiii_2 (2026-10-25): fnxf_xiii_2_handheld_gpu_460
    fnxf_xiii_2::small_alloc::Enable();  // fnxf_xiii_2 (2026-11-19): fnxf_xiii_2_small_alloc_mb (cpu/fnxf_xiii_2_small_alloc.cpp)
#if REX_PLATFORM_SWITCH && FNXF_XIII_2_RENUT_RENDERER
    fnxf_xiii_2::TicWidthTest();  // fnxf_xiii_2 (2026-11-19): fnxf_xiii_2_diag_tic_width_test, before the renderer's device
#endif
#if FNXF_XIII_2_RENUT_RENDERER
    if (fnxf_xiii_2::renut_gpu::Active()) {
      // No SDK graphics system and no GPU plugin: the renderer is the app's.
      renut::gpu::ConfigureRuntime(config);
#if REX_PLATFORM_SWITCH
      // fnxf_xiii_2 (2026-10-25): the boot menu (language, frame interval, resolution, anti-aliasing, upscaler): at the
      // first start (no fnxf_xiii_2_settings.ini) or with the left stick held pressed in; its settings applied at every
      // start. Before the shader pre-pass: when the shaders have to be compiled again (a new build), the menu does
      // not wait for it (the pre-pass reads none of the menu's settings).
      // fnxf_xiii_2 (2026-12-02): the window's present helper (fnxf_xiii_2_async_present) is not started by the menu's or
      // the pre-pass's frames: its thread's memory (144 KB) would be made here, among what they build, and stay
      // there for the whole run (session 145: at 68.6 MB of the heap). The game's first frame starts it.
      RexSwitchPerfAsyncPresentHold(1);
      // fnxf_xiii_2 (2026-12-02, diagnostic; with log_diagnostics and the share's test,
      // fnxf_xiii_2_diag_prepass_recompile_one_in): the heap as the menu and the pre-pass find it, and every block
      // tracked from here on, so the map before the pool lists all that the two of them made and left, by site.
      // Session 149 tracked from the pre-pass's start and found nothing of its own left; what the menu and the
      // pre-pass's start check make before that (a pack's texts and the flag sets' opening line were still in use
      // at 6.6 MB) it could not see. Each allocation walks its stack meanwhile: seconds more at such a start.
      if (REXCVAR_GET(log_diagnostics) && REXCVAR_GET(fnxf_xiii_2_diag_prepass_recompile_one_in) > 0) {
        renut::gpu::LogHeapMap("before the boot menu");
        renut::nxs::HeapSitesTrackSmall(true);
      }
      renut::nxs::RunBootMenu(user_data_root());  // fnxf_xiii_2 (2026-10-28): the achievements
      // fnxf_xiii_2 (2026-10-21): the game's shaders, found in its files, translated and compiled on the console before
      // the window exists (the pre-pass draws on it itself); at once when they all are already.
      // fnxf_xiii_2 (2026-11-20): and the DLC packages' (dlcs/, and the old place under the user data folder: the
      // content manager reads whichever is used, sdk content_manager.cpp content_dlc_root); a missing folder lists
      // nothing. Their shaders the game lacks (about 1,150 for FF XIII-2's DLC) are then compiled here too.
      renut::nxs::RunSwitchShaderPrepass(
          "sdmc:/switch/fnxf_xiii-2/assets",
          {"sdmc:/switch/fnxf_xiii-2/dlcs", "sdmc:/switch/fnxf_xiii-2/User/0000000000000000/53510806/00000002"});
#if FNXF_XIII_2_PGO_GENERATE
      // fnxf_xiii_2 (2026-10-26): the counts up to here (the pre-pass, when it compiled) as a part of their own.
      fnxf_xiii_2::PgoDump("prepass");
#endif
      // fnxf_xiii_2 (2026-12-01): the common pool (nx_shaders/thread_alloc.h) is made only here. The boot menu and the shader
      // pre-pass above (one screen, one heap) have the whole heap to themselves, and what they held is freed by now;
      // before, the pool's 1,920 MB was reserved at the process's first allocation and a pre-pass with no shader
      // stored yet ran out of heap beside it. Then the game's start-up and the renderer's device take theirs from it.
      // fnxf_xiii_2 (2026-12-02): with the heap's state in the line (what the pre-pass left: the pool takes fewer
      // pieces where the game's own large blocks would not fit beside it, thread_alloc.h kGameBlocksMB).
      // fnxf_xiii_2 (2026-12-02, diagnostic): the heap right before the pool and right after it ("[heapmap]"), and the
      // small blocks' tracking, on since the pre-pass's first compile thread, off again (thread_alloc.h
      // HeapSitesTrackSmall).
      // fnxf_xiii_2 (2026-12-02): and the language pack the menu's or the pre-pass's text had read goes too (session
      // 145: its 3,400 blocks, 10 MB, lay between 0.7 and 77.7 MB of the heap, read while the pre-pass loaded its
      // tables around them, and kept the heap's lowest part 78 MB long with 17 MB in use: the pool began above
      // them). GlyphsInit below reads it again, as at a start that showed neither screen.
      fnxf_xiii_2::CloseLangPack();
      RexSwitchPerfAsyncPresentHold(0);
      if (REXCVAR_GET(log_diagnostics)) {
        renut::gpu::LogHeapMap("before the pool");
        renut::nxs::HeapSitesTrackSmall(false);
      }
      {
        renut::nxs::PoolStartInfo pool{};
        renut::nxs::PoolStart(&pool);
        REXLOG_INFO("[pool] common pool made after the boot menu and the shader pre-pass: {} of {} pieces of 64 MB{}{}; "
                    "the heap before it: {} MB in use, largest free block {} MB, {} empty slab chunks given back; after "
                    "it: largest free block {} MB",
                    pool.pieces, renut::nxs::kPoolPieces,
                    pool.pieces ? "" : " (no room for it in one piece: the reservations of before)",
                    pool.pieces && !pool.game_blocks_fit ? " (the game's large blocks do NOT fit beside it)" : "",
                    pool.heap_in_use >> 20, pool.largest_before >> 20, pool.chunks_freed, pool.largest_after >> 20);
      }
      if (REXCVAR_GET(log_diagnostics))
        renut::gpu::LogHeapMap("after the pool");
#endif
    }
#endif
    // fnxf_xiii_2 (2026-10-25): the language pack (fnxf_xiii_2_lang, which the boot menu sets: so after it): its characters,
    // then its texts (written with them), its pictures and layouts, then the file reads watched (for its changes to
    // the game's files: fnxf_xiii_2_wpd_patch.cpp; and fnxf_xiii_2_diag_texture_sources).
    fnxf_xiii_2::GlyphsInit();
    fnxf_xiii_2::TextsInit();
    fnxf_xiii_2::ImagesInit();
    fnxf_xiii_2::LayoutsInit();
    fnxf_xiii_2::SwitchButtonsInit();  // fnxf_xiii_2 (2026-10-25): the controller picture
    fnxf_xiii_2::TextureSourcesInit();
  }

#if FNXF_XIII_2_RENUT_RENDERER
  void OnWindowPixelSizeChanged(uint32_t pixel_width, uint32_t pixel_height) override {
    rex::ReXApp::OnWindowPixelSizeChanged(pixel_width, pixel_height);
    if (fnxf_xiii_2::renut_gpu::Active()) renut::gpu::OnWindowResized();
  }
#endif

  void OnPostSetup() override {
    fnxf_xiii_2::LogEnhancements();
    fnxf_xiii_2::profiler::Start();  // fnxf_xiii_2 (2026-10-24): the Switch CPU profiler, when fnxf_xiii_2_cpu_profiler asks for it
  }

  void OnShutdown() override {
#if FNXF_XIII_2_PGO_GENERATE
    fnxf_xiii_2::PgoDump();
#endif
#if FNXF_XIII_2_RENUT_RENDERER
    if (fnxf_xiii_2::renut_gpu::Active()) renut::gpu::ShutdownRenderer();
#endif
  }

  // The game's files. Switch: always sdmc:/switch/fnxf_xiii-2/assets. PC: game_data_root from fnxf_xiii_2.toml, else an
  // "assets" folder next to the executable.
  void OnConfigurePaths(rex::PathConfig& paths) override {
#if REX_PLATFORM_SWITCH
    // The rooted form: libstdc++ takes "sdmc:/..." for a relative path and std::filesystem::absolute put the current
    // directory in front of it (Runtime::SetupVfs threw: "sdmc:/switch/fnxf_xiii-2/sdmc:/switch/fnxf_xiii-2/assets").
    // newlib resolves "/switch/..." on the SD card.
    paths.game_data_root = "/switch/fnxf_xiii-2/assets";
    // fnxf_xiii_2 (2026-10-23): the user data (saves, achievements, the runtime's cache) in a "User" folder next to the
    // NRO, not in "fnxf_xiii_2" (the SDK's default: the app's name under the user folder, which on the Switch is the NRO's
    // folder). A user_data_root / cache_root in fnxf_xiii_2.toml still wins (rex_app.cpp applies it after this).
    paths.user_data_root = "/switch/fnxf_xiii-2/User";
    paths.cache_root = "/switch/fnxf_xiii-2/User/cache";
    // fnxf_xiii_2 (2026-11-10): FF XIII's saves (its title 535107E4, this game's XEX alternate title ID) from FNXF XIII's
    // folder, unless fnxf_xiii_2.toml names another. FF XIII-2 counts them at New Game (sub_8250CB88: the XDK's cross-title
    // enumeration, XamContentAggregateCreateEnumerator) and sets its "FF XIII save found" flag.
    if (REXCVAR_GET(content_alternate_roots).empty())
      REXCVAR_SET(content_alternate_roots, std::string("535107E4=/switch/fnxf_xiii/User"));
#else
    if (paths.game_data_root.empty()) {
      const auto folder = rex::filesystem::GetExecutableFolder();
      std::error_code ec;
      if (!folder.empty() && std::filesystem::is_directory(folder / "assets", ec))
        paths.game_data_root = folder / "assets";
    }
#endif
    // fnxf_xiii_2 (2026-12-05): UPDATE: is the game's folder too (an update_data_root in fnxf_xiii_2.toml still wins).
    // The title update's default.xexp makes the game read its patch archives from "UPDATE:/" (filelist_patch_e,
    // filelist_patch_scr_e, white_patch_e, white_patch_scr_e .x360.bin, beside default.xex as the README has them);
    // without the device those opens failed ("ResolvePath(UPDATE:\) failed - device not found") and the game ran on
    // the disc's data alone. (A default.xex patched beforehand had the strings as "D:/", the game's folder: it worked.)
    if (paths.update_data_root.empty())
      paths.update_data_root = paths.game_data_root;
  }

  std::optional<rex::PathConfig> OnFinalizePaths(const rex::PathConfig& defaults,
                                                 std::function<void(rex::PathConfig)> resume) override {
#if FNXF_XIII_2_RENUT_RENDERER
    // The window exists here: Renut's renderer comes up before the game starts.
    if (fnxf_xiii_2::renut_gpu::Active())
      renut::gpu::StartRenderer();
#endif
    return rex::ReXApp::OnFinalizePaths(defaults, std::move(resume));
  }
};
