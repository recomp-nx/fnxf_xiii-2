# fnxf_xiii_2: an Xbox 360 game recompiled with ReXGlue, for the Nintendo Switch (only: no PC build since 2026-10-29).
#
# The renderer: reNut's Direct3D-level renderer through plume's deko3d back end.

cmake_minimum_required(VERSION 3.25)
project(fnxf_xiii_2 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT REXGLUE_PLATFORM_SWITCH)
    message(FATAL_ERROR "fnxf_xiii_2 builds for the Nintendo Switch only: configure with "
                        "tools/switch/cmake/switch-devkitA64.cmake (build_switch.py does it)")
endif()

# Switch toolchain flags (see the measurements behind them in the project's history).
add_compile_options(-mearly-ra=none -mno-outline-atomics)
add_link_options(-mearly-ra=none)

# fnxf_xiii_2 (2026-10-30): the optimisation level and link-time optimisation (build_switch.py --opt O2|O3 --lto, the
# build_switch_o2_lto.bat / build_switch_o3_lto.bat builds, each in a folder of its own). Set before the SDK is added,
# so its targets get them too. FNXF_XIII_2_OPT empty: as before (-O3: CMake's Release flags and the SDK's own).
# uam keeps its own -O2 (its CMakeLists), the function registration its -O0 (below). With FNXF_XIII_2_LTO, every C and C++
# object but uam's (thirdparty/plume/CMakeLists.txt: Mesa's front end came out wrong with it) holds GCC's intermediate
# code (no machine code: -flto's default, no fat objects) and the NRO's link compiles
# the whole program at once, with the same level (-flto=auto: the link uses as many jobs as there are cores), and
# -fipa-pta. With PGO: the counters are placed when each file is compiled, so a profile made at the same level without
# LTO fits (build_switch.py: pgo/ for -O3, pgo-o2/ for -O2).
set(FNXF_XIII_2_OPT "" CACHE STRING "Optimisation level of every target: O2, O3, or empty (O3, as before)")
option(FNXF_XIII_2_LTO "Link-time optimisation of the whole NRO" OFF)
if(FNXF_XIII_2_OPT)
    if(NOT FNXF_XIII_2_OPT MATCHES "^O[23]$")
        message(FATAL_ERROR "FNXF_XIII_2_OPT is O2, O3 or empty, not '${FNXF_XIII_2_OPT}'")
    endif()
    set(CMAKE_C_FLAGS_RELEASE "-${FNXF_XIII_2_OPT} -DNDEBUG")
    set(CMAKE_CXX_FLAGS_RELEASE "-${FNXF_XIII_2_OPT} -DNDEBUG")
    set(REXGLUE_RELEASE_OPT "-${FNXF_XIII_2_OPT}")
endif()
set(FNXF_XIII_2_OPT_FLAG "-O3")
if(FNXF_XIII_2_OPT)
    set(FNXF_XIII_2_OPT_FLAG "-${FNXF_XIII_2_OPT}")
endif()
if(FNXF_XIII_2_LTO)
    # -fipa-pta: points-to analysis across functions (and, at the LTO link, across the whole program): which memory a
    # pointer can reach, so loads and stores through others may move past it. Its cost grows with the program: the
    # link's time and memory above all.
    add_compile_options($<$<COMPILE_LANGUAGE:C,CXX>:-flto=auto> $<$<COMPILE_LANGUAGE:C,CXX>:-fipa-pta>)
    # The link compiles the code: the same level, and the options the results depend on given again (GCC keeps them
    # with each function too): no fused multiply-add (the guest's float results), no outline atomics.
    add_link_options(-flto=auto ${FNXF_XIII_2_OPT_FLAG} -fipa-pta -ffp-contract=off -fno-strict-aliasing
                     -mno-outline-atomics)
    # fnxf_xiii_2 (2026-12-30, from mf2_nx): GCC 15's incremental LTO (devkitA64 is GCC 16.1). The link's
    # code generation (LTRANS) results are cached per partition in <build folder>/lto-cache, a folder that must exist
    # (made here, at configure time); a partition the next link produces again is taken from the cache instead of
    # being compiled. The whole-program analysis (WPA, one thread, with -fipa-pta) still runs at every link.
    # -flto-partition=cache: GCC's partitioning made for the cache (related symbols kept together, so a small change
    # touches few partitions); the default is "balanced". -flto-incremental-cache-size: entries (one a partition)
    # after which the oldest are pruned.
    # Several links may share the cache (GCC locks it). FNXF_XIII_2_LTO_INCREMENTAL=OFF: the links as before.
    # (2027-01-01) The size must be more than the partitions of one link: with 512 and some more of them the first ones were thrown out before the
    # link's last step read them ("cannot find ltrans0000.ltrans.o").
    option(FNXF_XIII_2_LTO_INCREMENTAL "With FNXF_XIII_2_LTO: cache the link's code generation per partition (GCC -flto-incremental)" ON)
    if(FNXF_XIII_2_LTO_INCREMENTAL)
        set(FNXF_XIII_2_LTO_CACHE "${CMAKE_BINARY_DIR}/lto-cache")
        file(MAKE_DIRECTORY "${FNXF_XIII_2_LTO_CACHE}")
        add_link_options("-flto-incremental=${FNXF_XIII_2_LTO_CACHE}" -flto-incremental-cache-size=8192 -flto-partition=cache)
    endif()
endif()
message(STATUS "fnxf_xiii_2: optimisation ${FNXF_XIII_2_OPT_FLAG}, link-time optimisation ${FNXF_XIII_2_LTO} (incremental: ${FNXF_XIII_2_LTO_INCREMENTAL})")

# fnxf_xiii_2 (2026-10-21): profile-guided optimisation (src/pgo_switch.h). FNXF_XIII_2_PGO=generate: every target (set before the SDK is added, so its targets too) compiled
# and linked with -fprofile-generate (the counts go to /switch/fnxf_xiii-2/pgo on the SD card); FNXF_XIII_2_PGO=use: with
# -fprofile-use from FNXF_XIII_2_PGO_DIR (the folder copied back from the console), in the same build folder (GCC names a
# profile after the object's path).
set(FNXF_XIII_2_PGO "" CACHE STRING "Profile-guided optimisation: generate, use or empty")
set(FNXF_XIII_2_PGO_DIR "${CMAKE_BINARY_DIR}/pgo" CACHE PATH "The profile (FNXF_XIII_2_PGO=use)")
# fnxf_xiii_2 (2026-10-25): the prefix as GCC sees the object's path. GCC compares it byte for byte with its working
# folder (getpwd: backslashes on Windows) joined to the object's name, so a prefix with forward slashes never matched
# there ("does not start with profile prefix"): every profile kept the whole path, out#switch-pgo#... in the profiling
# build, which the release in out/switch then looked for as out#switch#... and never found.
if(CMAKE_HOST_WIN32)
    file(TO_NATIVE_PATH "${CMAKE_BINARY_DIR}" FNXF_XIII_2_PGO_PREFIX)
else()
    set(FNXF_XIII_2_PGO_PREFIX "${CMAKE_BINARY_DIR}")
endif()
# fnxf_xiii_2 (2026-10-26): the profiling build numbers its functions inside their file (the same wherever the project
# is) and writes each object's function list (-ftest-coverage: a .gcno beside it, the code unchanged); the release
# keeps GCC's own ids (a hash of the name, and for a function not visible outside its file also of its source's path),
# and tools/pgo_unpack.py gives every function of the profile the id the release looks for (tools/pgo_functions.py).
# The release cannot number them too: GCC crashes at -fprofile-use on a file with a C++ thunk when it does
# (read_thunk_profile; threading_posix.cpp, "internal compiler error: Segmentation fault").
set(FNXF_XIII_2_PGO_ID --param=profile-func-internal-id=1 -ftest-coverage)
# fnxf_xiii_2 (2026-11-18): the indirect-call census (tools/indirect_calls.py) in the Switch build, only while
# app/indirect_census_on.txt exists (a diagnostic build: every bctrl reports its target).
# fnxf_xiii_2 (2026-11-18): tools/single_floats.py's forms back to the double ones while app/single_floats_off.txt exists
# (to measure the pass: it has no --restore).
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/single_floats_off.txt")
    add_compile_definitions(REX_SINGLE_FLOATS_OFF=1)
endif()
# fnxf_xiii_2 (2026-11-18): tools/pch_cold_traps.py's attribute off (the inline trap helper back) while
# app/cold_traps_off.txt exists (the pass has no --restore).
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/cold_traps_off.txt")
    add_compile_definitions(REX_TRAP_ATTR=)
endif()
# fnxf_xiii_2 (2026-11-18, D2): the store cards off in the whole build while app/store_cards_off.txt exists: the generated
# code's stores mark no card (REX_STORE_CARDS_OFF) and Renut hashes every cached stream again instead of trusting
# the cards (fnxf_xiii_2_renut_tuning.cpp). A measurement: main thread against render thread.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/store_cards_off.txt")
    add_compile_definitions(REX_STORE_CARDS_OFF=1)
endif()
# fnxf_xiii_2 (2026-11-19): the dead-register passes (tools/leaf_dead_stores.py, tools/dead_ctx_defs.py in
# tools/post_codegen_switch.py). app/dead_defs_off.txt: every register written as before. app/dead_defs_poison.txt: a
# TEST build: each register the passes call dead gets 0xDEADBEEF... (a signalling NaN for floats), so a reader the
# analysis missed breaks the game visibly.
# fnxf_xiii_2 (2026-12-31, from fnxf_xiii_lr): the split (NOTES.md): the drawing half of a frame on a thread of its own with its own copy of the
# game's memory (sdk rex/ppc/split.h, tools/split_stores.py, src/cpu/fnxf_xiii_2_split.cpp). OFF: not compiled in.
option(FNXF_XIII_2_SPLIT "The drawing half of a frame on a thread of its own" ON)
if(FNXF_XIII_2_SPLIT AND REXGLUE_PLATFORM_SWITCH)
    add_compile_definitions(REX_SPLIT=1)
endif()
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/dead_defs_off.txt")
    add_compile_definitions(REX_DEAD_DEFS_KEEP=1 REX_LEAF_DEAD_KEEP=1)
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/dead_defs_poison.txt")
    add_compile_definitions(REX_DEAD_DEFS_POISON=1 REX_LEAF_DEAD_POISON=1)
endif()
# fnxf_xiii_2 (2026-11-18): every guest load and store of the generated code reports its address while g_rex_rw_log is
# set (tools/rw_log_pch.py's block in the pch), while app/rw_log_on.txt exists. A diagnostic build: slow.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/rw_log_on.txt")
    add_compile_definitions(REX_RW_LOG=1)
endif()
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/indirect_census_on.txt")
    add_compile_definitions(REX_INDIRECT_CENSUS_ON=1)
endif()
if(FNXF_XIII_2_PGO STREQUAL "generate")
    # 2026-10-22: no value profiling (-fno-profile-values): its indirect-call profiler in devkitA64's prebuilt libgcov
    # reads its thread-local through TPIDR_EL0, which Horizon does not set for homebrew (libnx's TLS is behind
    # TPIDRRO_EL0, -mtp=soft): the first indirect call faulted and the instrumented build hung before its log
    # fnxf_xiii_2 (2026-10-24): -fprofile-prefix-path: each profile named after its object's path inside the build folder
    # (a#b#c.gcda), not the whole path of this PC: the profiling build has a folder of its own (build_switch.py --pgo
    # generate: out/switch-pgo) and the release finds the counts by the same names in out/switch.
    add_compile_options(-fprofile-generate=/switch/fnxf_xiii-2/pgo -fprofile-update=prefer-atomic -fno-profile-values
                        -fprofile-prefix-path=${FNXF_XIII_2_PGO_PREFIX} ${FNXF_XIII_2_PGO_ID})
    # fnxf_xiii_2 (2026-10-25): every object's profile registered with src/pgo_switch.cpp instead of libgcov (one file per
    # run written there; libgcov's one file per object never finished on the SD card).
    add_link_options(-fprofile-generate=/switch/fnxf_xiii-2/pgo -fno-profile-values -Wl,--wrap=__gcov_init)
    add_compile_definitions(FNXF_XIII_2_PGO_GENERATE=1)
    # fnxf_xiii_2 (2026-10-30): where src/pgo_switch.cpp writes its runs (the -O2 profiling build: /switch/fnxf_xiii-2/pgo-o2,
    # build_switch.py). The counters' own names keep /switch/fnxf_xiii-2/pgo (tools/pgo_unpack.py reads them so).
    set(FNXF_XIII_2_PGO_RUN_DIR "/switch/fnxf_xiii-2/pgo" CACHE STRING "The SD card's folder for the profiling build's runs")
    add_compile_definitions(FNXF_XIII_2_PGO_RUN_DIR="${FNXF_XIII_2_PGO_RUN_DIR}")
elseif(FNXF_XIII_2_PGO STREQUAL "use")
    # 2026-10-25: -Wno-missing-profile dropped: an object without its counts is now reported (a path mismatch showed
    # nothing before).
    # fnxf_xiii_2 (2026-10-26): -fprofile-correction: counts that do not add up (a branch's edges against its block's
    # count) are smoothed instead of stopping the build ("corrupted profile info: profile data is not flow-consistent",
    # glcpp-parse.y): the pre-pass part scaled down by tools/pgo_unpack.py rounds each count on its own, its snapshot
    # was taken while threads ran, and the counters of code several threads run are not updated as one.
    add_compile_options(-fprofile-use=${FNXF_XIII_2_PGO_DIR} -fprofile-partial-training -fprofile-correction
                        -fno-profile-values -Wno-coverage-mismatch -fprofile-prefix-path=${FNXF_XIII_2_PGO_PREFIX})
    add_link_options(-fprofile-use=${FNXF_XIII_2_PGO_DIR} -fprofile-partial-training -fprofile-correction
                     -fno-profile-values)
    # fnxf_xiii_2 (2026-10-26): the profile's id (build_switch.py: from pgo/'s runs) in every compile line: a new
    # profile compiles everything again with it, the same one nothing (the .gcda files are not in ninja's dependencies).
    if(FNXF_XIII_2_PGO_PROFILE_ID)
        add_compile_definitions(FNXF_XIII_2_PGO_PROFILE_ID=${FNXF_XIII_2_PGO_PROFILE_ID})
    endif()
endif()

include(generated/rexglue.cmake)
# fnxf_xiii_2 (2026-10-26): the function registration (one function of about 44 000 calls, run once at start) without
# optimisation: GCC's -O2 on it took 81 minutes on one core, the build's longest step by far. Appended to the generated
# sources' options, so it comes after -O2 and wins. Without the precompiled header (made with -O2, GCC refuses it for
# -O0: "not used because '__OPTIMIZE__' not defined"); the file includes the same headers itself (fnxf_xiii_2_init.h).
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/generated/default/fnxf_xiii_2_register.cpp" APPEND PROPERTY COMPILE_OPTIONS -O0)
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/generated/default/fnxf_xiii_2_register.cpp" PROPERTY SKIP_PRECOMPILE_HEADERS ON)

set(FNXF_XIII_2_SOURCES
    src/main.cpp
    src/cpu/fnxf_xiii_2_enhancements.cpp
    src/fnxf_xiii_2_renderer_shared.cpp
    src/fnxf_xiii_2_stall_dump.cpp
    src/cpu/fnxf_xiii_2_wdb_diag.cpp  # fnxf_xiii_2 (2026-11-10): fnxf_xiii_2_diag_wdb
    src/fnxf_xiii_2_spin_barrier.cpp  # [fnxf_xiii_2 (2026-11-10): ported, sub_828B8298 / sub_828B8310]
    # src/fnxf_xiii_2_slot_wait_diag.cpp  [fnxf_xiii_2 (2026-11-09): FF XIII hooks, out until ported]
    src/fnxf_xiii_2_frame_pacing.cpp  # fnxf_xiii_2 (2026-11-10): its loading rule around the frame limiter, ported
    src/cpu/fnxf_xiii_2_native_zlib.cpp
    src/cpu/fnxf_xiii_2_native_crt.cpp
    src/cpu/fnxf_xiii_2_split.cpp  # fnxf_xiii_2 (2026-12-31): the state's record, fnxf_xiii_2_split
    src/cpu/fnxf_xiii_2_native_device.cpp  # fnxf_xiii_2 (2026-12-31): Direct3D's state setters as native code
    src/cpu/fnxf_xiii_2_native_draw_state.cpp  # fnxf_xiii_2 (2026-12-31): the draws' state calls as native code
    src/cpu/fnxf_xiii_2_native_bones.cpp  # fnxf_xiii_2 (2026-12-31): a bone's transform, sub_828AA158 and its callees (_claude/bones)
    src/cpu/fnxf_xiii_2_native_anim.cpp  # fnxf_xiii_2 (2026-12-31): two functions of the animation
    src/cpu/fnxf_xiii_2_native_vmath.cpp  # fnxf_xiii_2 (2026-11-10): ported to FF XIII-2 (sub_8228EFC0 / sub_8228F1F0)
    # src/cpu/fnxf_xiii_2_native_audio.cpp  [fnxf_xiii_2 (2026-11-09): FF XIII hooks, out until ported]
    src/cpu/fnxf_xiii_2_sync_diag.cpp  # fnxf_xiii_2 (2026-10-25): fnxf_xiii_2_diag_sync_waits  # fnxf_xiii_2 (2026-11-10): ported to FF XIII-2
    # src/cpu/fnxf_xiii_2_call_counts_diag.cpp  # fnxf_xiii_2 (2026-11-18): fnxf_xiii_2_diag_call_counts. TEMPORARY (diagnostic runs only: its hooks keep 24 functions from being called directly)
    src/cpu/fnxf_xiii_2_job_diag.cpp  # fnxf_xiii_2 (2026-10-25): fnxf_xiii_2_diag_jobs  [2026-11-18: ported to FF XIII-2 (sub_82886250)]
    src/cpu/fnxf_xiii_2_native_locks.cpp  # fnxf_xiii_2 (2026-10-25): fnxf_xiii_2_native_game_locks  # fnxf_xiii_2 (2026-11-10): ported to FF XIII-2
    src/cpu/fnxf_xiii_2_native_vector.cpp  # fnxf_xiii_2 (2026-11-05): fnxf_xiii_2_native_vector, the byte-vector fill-insert  # fnxf_xiii_2 (2026-11-10): ported to FF XIII-2
    # src/cpu/fnxf_xiii_2_mover_diag.cpp  # fnxf_xiii_2 (2026-11-06): fnxf_xiii_2_diag_block_mover  [fnxf_xiii_2 (2026-11-09): FF XIII hooks, out until ported]
    src/cpu/fnxf_xiii_2_parallel_memmove.cpp  # fnxf_xiii_2 (2026-11-06): the game's large memmoves on 3 cores
    src/fnxf_xiii_2_romfs.cpp  # fnxf_xiii_2 (2026-11-06): the port's own files in the NRO's romfs
    src/cpu/fnxf_xiii_2_render_resolution.cpp  # fnxf_xiii_2 (2026-10-25): fnxf_xiii_2_render_720p
    src/cpu/fnxf_xiii_2_texture_sources.cpp  # fnxf_xiii_2 (2026-10-25): fnxf_xiii_2_diag_texture_sources
    src/cpu/fnxf_xiii_2_skip_boot_prompts.cpp  # fnxf_xiii_2 (2026-10-25): fnxf_xiii_2_skip_boot_prompts  # fnxf_xiii_2 (2026-11-10): ported to FF XIII-2
    # src/cpu/fnxf_xiii_2_disc_swap.cpp  # fnxf_xiii_2 (2026-10-31): the disc swaps, every disc in the game folder  [fnxf_xiii_2 (2026-11-09): FF XIII-2 has one disc: removed]
    src/cpu/fnxf_xiii_2_game_log.cpp  # fnxf_xiii_2 (2026-11-01): fnxf_xiii_2_diag_game_log, the game's own debug messages  # fnxf_xiii_2 (2026-11-10): ported to FF XIII-2
    # src/cpu/fnxf_xiii_2_dflags_diag.cpp  # fnxf_xiii_2 (2026-11-01): fnxf_xiii_2_diag_dflags, the game's debug switches  [fnxf_xiii_2 (2026-11-09): FF XIII hooks, out until ported]
    src/cpu/fnxf_xiii_2_load_fade_fix.cpp  # fnxf_xiii_2 (2026-11-09): fnxf_xiii_2_fix_load_fade, the unplaced camera after a load
    # src/cpu/fnxf_xiii_2_touch_diag.cpp  # fnxf_xiii_2 (2026-11-01): fnxf_xiii_2_diag_touch_off, field collision bodies kept off  [fnxf_xiii_2 (2026-11-09): FF XIII hooks, out until ported]
    # src/cpu/fnxf_xiii_2_ai_axis_diag.cpp  # fnxf_xiii_2 (2026-11-01): fnxf_xiii_2_diag_ai_axis, the field AI's angle function  [fnxf_xiii_2 (2026-11-09): FF XIII hooks, out until ported]
    # src/cpu/fnxf_xiii_2_mesh_proxy_diag.cpp  # fnxf_xiii_2 (2026-11-01): fnxf_xiii_2_diag_mesh_proxy, the physics reading model vertices  [fnxf_xiii_2 (2026-11-09): FF XIII hooks, out until ported]
    # src/cpu/fnxf_xiii_2_move_floor_diag.cpp  # fnxf_xiii_2 (2026-11-01): fnxf_xiii_2_diag_move_floor, the boat's clips and bodies  [fnxf_xiii_2 (2026-11-09): FF XIII hooks, out until ported]
    src/cpu/fnxf_xiii_2_indirect_census.cpp  # fnxf_xiii_2 (2026-11-18): fnxf_xiii_2_diag_indirect_census
    src/cpu/fnxf_xiii_2_native_biquad.cpp  # fnxf_xiii_2 (2026-11-18): fnxf_xiii_2_native_biquad (the audio effect filter sub_82A34BB0)
    src/cpu/fnxf_xiii_2_native_effect_tracks.cpp  # fnxf_xiii_2 (2026-12-20): fnxf_xiii_2_native_effect_tracks, sub_828E2BA8 and its helpers (_claude/effect_tracks)
    src/cpu/fnxf_xiii_2_native_reverb.cpp  # fnxf_xiii_2 (2026-12-21): fnxf_xiii_lr's native, the reverb sub_82BB4008 (_claude/native_audio)
    src/cpu/fnxf_xiii_2_native_pan.cpp  # fnxf_xiii_2 (2026-12-21): fnxf_xiii_lr's native, the mono-to-six pan sub_82B99580 (_claude/native_audio)
    src/cpu/fnxf_xiii_2_native_gain.cpp  # fnxf_xiii_2 (2026-12-21): fnxf_xiii_lr's native, the gain sub_82B99D88 (_claude/native_audio)
    src/cpu/fnxf_xiii_2_native_upmix.cpp  # fnxf_xiii_2 (2026-12-21): fnxf_xiii_lr's native, the upmix sub_82B99990 (_claude/native_audio)
    src/cpu/fnxf_xiii_2_native_resample.cpp  # fnxf_xiii_2 (2026-12-21): fnxf_xiii_lr's native, the resampler sub_82BACAC0 (_claude/native_audio)
    src/cpu/fnxf_xiii_2_native_filter.cpp  # fnxf_xiii_2 (2026-12-21): fnxf_xiii_lr's native, the filter sub_82BAF138 (_claude/native_audio)
    src/cpu/fnxf_xiii_2_native_memcpy.cpp  # fnxf_xiii_2 (2026-12-21): fnxf_xiii_lr's native, the forward copy sub_82B62AC0 (_claude/native_audio)
    # src/cpu/fnxf_xiii_2_object_diag.cpp  # fnxf_xiii_2 (2026-11-18): fnxf_xiii_2_diag_objects. TEMPORARY (its hooks keep seven functions from direct calls)
    # src/cpu/fnxf_xiii_2_rw_log.cpp  # fnxf_xiii_2 (2026-11-18): fnxf_xiii_2_diag_rw_log (with app/rw_log_on.txt). TEMPORARY
    # src/cpu/fnxf_xiii_2_rw_jobs.cpp  # fnxf_xiii_2 (2026-11-18): fnxf_xiii_2_diag_rw_jobs (with app/rw_log_on.txt). TEMPORARY
    src/cpu/fnxf_xiii_2_worker_spin.cpp  # fnxf_xiii_2 (2026-11-18): fnxf_xiii_2_native_worker_loop, fnxf_xiii_2_worker_spin_us
    src/cpu/fnxf_xiii_2_half_rate.cpp  # fnxf_xiii_2 (2026-11-19): fnxf_xiii_2_half_rate_objects (a compromise, off by default)
    src/cpu/fnxf_xiii_2_small_alloc.cpp  # fnxf_xiii_2 (2026-11-19): fnxf_xiii_2_small_alloc_mb (per-thread small-block allocator, default 0)
    src/cpu/fnxf_xiii_2_core0.cpp  # fnxf_xiii_2 (2026-11-19): fnxf_xiii_2_main_thread_above, fnxf_xiii_2_workers_on_core0
    src/cpu/fnxf_xiii_2_native_slot_search.cpp  # fnxf_xiii_2 (2026-11-18): fnxf_xiii_2_native_slot_search
    src/cpu/fnxf_xiii_2_live_trigger_layout.cpp  # fnxf_xiii_2 (2026-11-18): fnxf_xiii_2_switch_live_trigger (the Live Trigger choice in the Switch's places)
    src/cpu/fnxf_xiii_2_cinematic_buttons.cpp  # fnxf_xiii_2 (2026-11-20): fnxf_xiii_2_switch_cinematic (the Cinematic Action buttons as the Switch's)
    src/cpu/fnxf_xiii_2_switch_texts.cpp  # fnxf_xiii_2 (2026-10-25): fnxf_xiii_2_switch_device_name  [2026-11-10: the text at +0 or +4, written only when it is the label]
    src/cpu/fnxf_xiii_2_menu_trim.cpp  # fnxf_xiii_2 (2026-11-11): the menus' store and network entries left out
    src/cpu/fnxf_xiii_2_lang_pack.cpp  # fnxf_xiii_2 (2026-10-25): fnxf_xiii_2_lang (lang/<name>.zip)
    src/cpu/fnxf_xiii_2_glyphs.cpp  # fnxf_xiii_2 (2026-10-25): the language pack's characters in the game's fonts
    src/cpu/fnxf_xiii_2_texts.cpp  # fnxf_xiii_2 (2026-10-25): the language pack's texts
    src/cpu/fnxf_xiii_2_images.cpp  # fnxf_xiii_2 (2026-10-25): the language pack's pictures
    src/cpu/fnxf_xiii_2_layouts.cpp  # fnxf_xiii_2 (2026-10-25): the language pack's UI layout changes
    src/cpu/fnxf_xiii_2_wpd_patch.cpp  # fnxf_xiii_2 (2026-10-25): changes to the game's WPD files as they load
    src/cpu/fnxf_xiii_2_switch_buttons.cpp  # fnxf_xiii_2 (2026-10-25): fnxf_xiii_2_switch_buttons
    src/cpu/fnxf_xiii_2_handheld_gpu.cpp  # fnxf_xiii_2 (2026-10-25): fnxf_xiii_2_handheld_gpu_460
    # fnxf_xiii_2 (2026-10-24): the CPU profiler (fnxf_xiii_2_cpu_profiler: the sampler, slow-frame reports, stall watchdog)
    src/profiler/profiler.cpp
    src/profiler/cpu_profiler_switch.cpp
    src/profiler/stall_watch_switch.cpp
)

if(FNXF_XIII_2_PGO STREQUAL "generate")
    list(APPEND FNXF_XIII_2_SOURCES src/pgo_switch.cpp)
endif()

add_executable(fnxf_xiii_2 ${FNXF_XIII_2_SOURCES})

# fnxf_xiii_2 (2026-11-09): FF XIII's budgeted heap compaction walk (made here from its sub_8279A0B8, with
# cpu/fnxf_xiii_2_mover_diag.cpp) is out until that function is found in FF XIII-2.
rexglue_setup_target(fnxf_xiii_2 GPU_PLUGINS xenos)
# fnxf_xiii_2 (2026-10-24): the linked Switch executable as out/switch/fnxf_xiii-2.elf (it had no extension); the NRO is made
# from it (rexglue_switch.cmake) and keeps its name, fnxf_xiii_2.nro.
set_target_properties(fnxf_xiii_2 PROPERTIES SUFFIX ".elf")

if(TARGET rexcore)
    target_compile_definitions(rexcore PRIVATE REX_SWITCH_FALLBACK_EXE="/switch/fnxf_xiii-2/fnxf_xiii-2.nro")
endif()

# The renderer: reNut's Direct3D-level renderer on plume's deko3d back end.
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/fnxf_xiii_2_renut_gpu.cmake")

# The guest's float results must not change (no fused multiply-add it did not have), and the translated code reads
# the same memory as different types.
# fnxf_xiii_2 (2026-11-27, the chocobo race's gauge): the DLL modules' code too (fnxf_xiii_2_z0070 ... _z0161,
# generated/default/dll_targets.cmake): built without these, GCC's type-based aliasing moved z0130's `lwz r5,172(r1)`
# above the `stfd f13,168(r1)` it reads (sub_888226B8 at 0x88827378, the race's SP: fctiwz, then the setter), so the
# gauge got a stale stack word (0 or 0x....FFFF: empty or full, blinking) instead of SP.
set(FNXF_XIII_2_GUEST_CODE_TARGETS fnxf_xiii_2 fnxf_xiii_2_recomp fnxf_xiii_2_z0070 fnxf_xiii_2_z0130 fnxf_xiii_2_z0160
    fnxf_xiii_2_z0161)
foreach(_t ${FNXF_XIII_2_GUEST_CODE_TARGETS})
    if(TARGET ${_t})
        target_compile_options(${_t} PRIVATE -ffp-contract=off -fno-strict-aliasing)
    endif()
endforeach()
# fnxf_xiii_2 (2026-11-01, diagnostic): build_switch.py --portable-fp: the instruction helpers of rex/ppc in their portable
# form (the expressions the code generator emitted before the AArch64 ones: as on x86, close to Xenia) instead of the
# AArch64 forms (vmx_fp.h's NEON paths, fpu_est.h's hardware tables, intrinsics.h's NEON helpers, context.h's record
# form). To tell whether one of those changes what the game does.
option(FNXF_XIII_2_PORTABLE_FP "Diagnostic: the portable forms of the PowerPC instruction helpers" OFF)
if(FNXF_XIII_2_PORTABLE_FP)
    foreach(_t ${FNXF_XIII_2_GUEST_CODE_TARGETS})
        if(TARGET ${_t})
            target_compile_definitions(${_t} PRIVATE REX_VMX_FP_PORTABLE=1 REX_VMX_HELPERS_X86_FORM=1
                                                     REX_SETFROMMASK_MOVEMASK=1)
        endif()
    endforeach()
    message(STATUS "fnxf_xiii_2: FNXF_XIII_2_PORTABLE_FP: the portable instruction helpers (diagnostic)")
endif()

# fnxf_xiii_2 (2026-12-23, from FNXF XIII-LR): the prefetch rules in the generated code (tools/prefetch_ahead.py,
# app/config/prefetch_ahead.txt, from the memtrace search on two Xenia recordings of XIII-2), compiled in with no
# run-time test. OFF: the statements are nothing. FNXF_XIII_2_PREFETCH_AHEAD_L2: every rule's line into the L2 only.
option(FNXF_XIII_2_PREFETCH_AHEAD "The prefetch rules in the generated code" ON)
option(FNXF_XIII_2_PREFETCH_AHEAD_L2 "With FNXF_XIII_2_PREFETCH_AHEAD: every rule's line into the L2 only (a measurement)" OFF)
# fnxf_xiii_2 (2026-12-28, from FNXF XIII, there 2026-12-23, from FNXF XIII-LR): two run-time switches of the generated code fixed at compile time (each was a load
# and a test at every site; tools/msr_fences.py, tools/guest_cas.py). Each option brings its run-time form back.
option(FNXF_XIII_2_GUEST_ATOMIC_LOCK_SWITCH "Diagnostic: the run-time guest lock mode (fnxf_xiii_2_guest_atomic_lock); OFF: mode 0" OFF)
option(FNXF_XIII_2_ATOMIC_LEGACY_BARRIER_SWITCH "Diagnostic: the run-time dmb after the guest's atomic pairs (g_rex_atomic_legacy_barrier)" OFF)
foreach(_t fnxf_xiii_2 fnxf_xiii_2_recomp)
    if(TARGET ${_t} AND FNXF_XIII_2_GUEST_ATOMIC_LOCK_SWITCH)
        target_compile_definitions(${_t} PRIVATE REX_GUEST_ATOMIC_LOCK_SWITCH=1)
    endif()
    if(TARGET ${_t} AND FNXF_XIII_2_ATOMIC_LEGACY_BARRIER_SWITCH)
        target_compile_definitions(${_t} PRIVATE REX_ATOMIC_LEGACY_BARRIER_SWITCH=1)
    endif()
endforeach()
foreach(_t fnxf_xiii_2 fnxf_xiii_2_recomp)
    if(TARGET ${_t} AND FNXF_XIII_2_PREFETCH_AHEAD)
        target_compile_definitions(${_t} PRIVATE FNXF_XIII_2_PREFETCH_AHEAD=1)
        if(FNXF_XIII_2_PREFETCH_AHEAD_L2)
            target_compile_definitions(${_t} PRIVATE FNXF_XIII_2_PREFETCH_AHEAD_L2=1)
        endif()
    endif()
endforeach()
message(STATUS "fnxf_xiii_2: prefetch rules ${FNXF_XIII_2_PREFETCH_AHEAD} (L2 only: ${FNXF_XIII_2_PREFETCH_AHEAD_L2})")

target_include_directories(fnxf_xiii_2 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src" "${REXSDK_DIR}/src/core"
    "${REXSDK_DIR}/thirdparty/stb")  # fnxf_xiii_2 (2026-10-25): stb_image for the language pack's glyphs
# fnxf_xiii_2 (2026-10-23): native zlib for the game's decompression (src/cpu/fnxf_xiii_2_native_zlib.cpp).
target_link_libraries(fnxf_xiii_2 PRIVATE "${DEVKITPRO}/portlibs/switch/lib/libz.a")
target_include_directories(fnxf_xiii_2 PRIVATE "${DEVKITPRO}/portlibs/switch/include")
foreach(_dep xxhash)
    if(TARGET ${_dep})
        target_include_directories(fnxf_xiii_2 PRIVATE $<TARGET_PROPERTY:${_dep},INTERFACE_INCLUDE_DIRECTORIES>)
    endif()
endforeach()

# fnxf_xiii_2 (2026-10-27): the NRO's icon, app/icon/icon.jpg (256x256 JPEG) when there is one (libnx's default
# otherwise). It is Square Enix's artwork: never part of the published kit (tools/make_kit.py leaves it out). The
# folder is a configure dependency, so an icon put there later is picked up (a changed one packs the NRO again).
# fnxf_xiii_2 (2026-11-08): app/icon/icon.png, when there is one, comes first: at build time scaled to 256x256 and saved as
# a JPEG of at most 100 kB (102,400 bytes) (tools/make_icon.py: the highest quality that fits; the Python standard library only)
# into the build folder; a changed PNG makes it again.
set(FNXF_XIII_2_ICON "${CMAKE_CURRENT_SOURCE_DIR}/icon/icon.jpg")
set(FNXF_XIII_2_ICON_PNG "${CMAKE_CURRENT_SOURCE_DIR}/icon/icon.png")
set(FNXF_XIII_2_ICON_ARG)
if(EXISTS "${FNXF_XIII_2_ICON_PNG}")
    find_program(FNXF_XIII_2_PYTHON NAMES python3 python py NO_CMAKE_FIND_ROOT_PATH REQUIRED)
    set(FNXF_XIII_2_ICON_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_icon.py")
    set(FNXF_XIII_2_ICON "${CMAKE_CURRENT_BINARY_DIR}/icon/icon.jpg")
    add_custom_command(OUTPUT "${FNXF_XIII_2_ICON}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/icon"
        COMMAND "${FNXF_XIII_2_PYTHON}" "${FNXF_XIII_2_ICON_SCRIPT}" "${FNXF_XIII_2_ICON_PNG}" "${FNXF_XIII_2_ICON}" 256 102400
        DEPENDS "${FNXF_XIII_2_ICON_PNG}" "${FNXF_XIII_2_ICON_SCRIPT}"
        COMMENT "Making the NRO's icon from app/icon/icon.png"
        VERBATIM)
    set(FNXF_XIII_2_ICON_ARG ICON "${FNXF_XIII_2_ICON}")  # fnxf_xiii_2 (2026-12-30): a dependency of the NRO's step, not of the link
elseif(EXISTS "${FNXF_XIII_2_ICON}")
    set(FNXF_XIII_2_ICON_ARG ICON "${FNXF_XIII_2_ICON}")
endif()
if(IS_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/icon")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/icon")
endif()
# fnxf_xiii_2 (2026-11-06): the port's own files in the NRO's romfs (src/fnxf_xiii_2_romfs.h): the repository's tex folder
# as romfs:/tex, and Renut's own shaders' DKSH (made with uam at build time: gpu.cmake renut_host_shader) as
# romfs:/shaders. Copied into a staging folder before each packaging; a changed or new file in tex, or a
# changed shader, packs the NRO again (the folder is a configure dependency).
# Not game data: that never goes in the NRO (the game's shaders are translated and compiled on the console).
set(FNXF_XIII_2_TEX_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../tex")
set(FNXF_XIII_2_ROMFS_DIR "${CMAKE_CURRENT_BINARY_DIR}/romfs")
get_property(FNXF_XIII_2_ROMFS_SHADER_FILES GLOBAL PROPERTY FNXF_XIII_2_ROMFS_SHADERS)
set(FNXF_XIII_2_ROMFS_ARG)
if(IS_DIRECTORY "${FNXF_XIII_2_TEX_DIR}" OR FNXF_XIII_2_ROMFS_SHADER_FILES)
    set(FNXF_XIII_2_ROMFS_STAGE
        COMMAND "${CMAKE_COMMAND}" -E rm -rf "${FNXF_XIII_2_ROMFS_DIR}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${FNXF_XIII_2_ROMFS_DIR}")
    if(IS_DIRECTORY "${FNXF_XIII_2_TEX_DIR}")
        file(GLOB FNXF_XIII_2_TEX_FILES CONFIGURE_DEPENDS "${FNXF_XIII_2_TEX_DIR}/*")
        list(APPEND FNXF_XIII_2_ROMFS_STAGE
            COMMAND "${CMAKE_COMMAND}" -E copy_directory "${FNXF_XIII_2_TEX_DIR}" "${FNXF_XIII_2_ROMFS_DIR}/tex")
    endif()
    if(FNXF_XIII_2_ROMFS_SHADER_FILES)
        list(APPEND FNXF_XIII_2_ROMFS_STAGE
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${FNXF_XIII_2_ROMFS_DIR}/shaders"
            COMMAND "${CMAKE_COMMAND}" -E copy ${FNXF_XIII_2_ROMFS_SHADER_FILES} "${FNXF_XIII_2_ROMFS_DIR}/shaders")
    else()
        message(STATUS "fnxf_xiii_2: no FNXF_XIII_2_UAM (the PC uam, build_switch.py): Renut's shaders are compiled on the console")
    endif()
    # fnxf_xiii_2 (2026-12-30, from mf2_nx): staged in a step of its own (a stamp file), before the NRO's step and not after
    # the link: a changed shader or tex file packs the NRO again with no link.
    set(FNXF_XIII_2_ROMFS_STAMP "${CMAKE_CURRENT_BINARY_DIR}/romfs.stamp")
    add_custom_command(OUTPUT "${FNXF_XIII_2_ROMFS_STAMP}" ${FNXF_XIII_2_ROMFS_STAGE}
        COMMAND "${CMAKE_COMMAND}" -E touch "${FNXF_XIII_2_ROMFS_STAMP}"
        DEPENDS ${FNXF_XIII_2_TEX_FILES} ${FNXF_XIII_2_ROMFS_SHADER_FILES}
        COMMENT "Staging the NRO's romfs (tex, shaders)"
        VERBATIM)
    set(FNXF_XIII_2_ROMFS_ARG ROMFS "${FNXF_XIII_2_ROMFS_DIR}" ROMFS_DEPENDS "${FNXF_XIII_2_ROMFS_STAMP}")
endif()
rexglue_switch_add_nro(fnxf_xiii_2
    NAME "FNXF XIII-2"
    AUTHOR "recomp-nx"
    VERSION "1.1.0"
    ${FNXF_XIII_2_ICON_ARG}
    ${FNXF_XIII_2_ROMFS_ARG})

# fnxf_xiii_2 (2026-10-26): FNXF_XIII_2_PGO=use: no "profile count data file not found" for code the profiling build never
# had in the game (the linker's --gc-sections dropped it: no profile written), the warning kept for everything else (a
# profile name that does not match shows there). zstd's and xxHash's copies of the shader recompiler, tiny-AES, plume's
# frame generation stub.
if(FNXF_XIII_2_PGO STREQUAL "use")
    foreach(_unused_target renut_zstd renut_xxhash tiny-aes)
        if(TARGET ${_unused_target})
            target_compile_options(${_unused_target} PRIVATE -Wno-missing-profile)
        endif()
    endforeach()
    if(TARGET plume)
        set_property(SOURCE "${CMAKE_SOURCE_DIR}/thirdparty/plume/plume_lsfg_stub.cpp"
                     DIRECTORY "${CMAKE_SOURCE_DIR}/thirdparty/plume" APPEND PROPERTY COMPILE_OPTIONS -Wno-missing-profile)
    endif()
endif()
