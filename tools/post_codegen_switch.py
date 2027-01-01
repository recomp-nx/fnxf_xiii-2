#!/usr/bin/env python3
"""fnxf_xiii_2 (2026-10-23): the post-codegen passes of the Switch build, only those proven exact on this tree.

Each was checked the same way: the processed tree against a fresh codegen, line by line, every changed line turned
back into its original by the pass's own definition; and the new form against the old on AArch64 with the Switch
compiler and flags (qemu-aarch64):
  - vec_byteswap.py       guest vector byte reversals without the table lookup (66,563 sites) and the mask-table
                          shuffles as one TBL (4,751): every table row, 3.3M comparisons, 0 differences;
  - vperm_one_source.py   a vperm of one register as one TBL (1,525): every control byte in every lane, 0 differences;
  - float_loads.py        single-precision loads swapped in the vector unit (35,567; the load kept volatile, as every
                          guest load here): 16M loads, flush to zero off and on, 0 differences; the integer statement
                          it removes is never read again (checked over all 36,173 sites);
  - vsel_neon.py          vsel as one NEON bit select (3,022): 1M comparisons, 0 differences;
  - vec_neon_forms.py     (2026-10-24) vslw without simde's second count check (485), vupkd3d128 types 0 and 4 as
                          TBL / SXTL (887), the scaled vcsxwfp / vcuxwfp as one SCVTF #n (736): 124M comparisons
                          (every rounding mode, flush to zero off and on), 0 differences
                          (sdk/tests/vec_neon_forms_test.cpp);
  - store_cards.py        (2026-10-24, last) every guest store outside the stack also zeroes its 4 KB page's card
                          (131,243 scalar, 32,195 vector, 445 stwcx./stdcx., 36 dcbz; 134,950 stack stores left plain),
                          so Renut proves its cached vertex, index and texture copies by the cards instead of hashing
                          them again (fnxf_xiii_2_renut_store_cards). A card is a byte in the guest window's first MB, which
                          the game never uses: the game's own memory is written exactly as before. The host writers of
                          guest memory mark theirs too (the SDK's CRT hooks and file reads, fnxf_xiii_2_native_crt / _zlib /
                          _vmath, the memexport results); fnxf_xiii_2_renut_store_cards_verify=true hashes every copy the
                          cards prove and logs any that changed under clean cards ("[cards] ... marks none").
The other steps of tools/post_codegen.py are not run: they were written for an older layout of the generated code and
none has been checked on this one.

Every pass is idempotent; a second run changes nothing. Run on a fresh codegen (build_switch.py does).
  python tools/post_codegen_switch.py --gen app/generated/default [--force]

fnxf_xiii_2 (2026-10-25): skipped when nothing changed since its last run: post_codegen_switch.stamp in the generated
folder holds what the tree looked like when the passes finished (the number of generated .cpp / .h files, the latest
modification time among them, their total size) and a hash of the pass scripts. A codegen that wrote any file, a
changed pass, or a file edited by hand runs them all again (on the whole tree: they are idempotent); --force always.
"""
import argparse
import hashlib
import json
import os
import subprocess
import sys

TOOLS = os.path.dirname(os.path.abspath(__file__))
# fnxf_xiii_2 (2026-11-18, C-6): inline_leaves.py runs twice: --restore first (the other passes must not see its copies),
# and its copies just before store_cards.py (which then cards the copies too, as on the PC). INLINE_RESTORE is the
# first run's name here.
INLINE_RESTORE = 'inline_leaves.py --restore'
DRAW_SKIP_RESTORE = 'draw_skip.py --restore'  # fnxf_xiii_2 (2026-11-19): its lines out before the passes that read the code
PASSES = ['split_stores.py --restore',  # fnxf_xiii_2 (2026-12-31): its forms out first, as the late passes' below
          DRAW_SKIP_RESTORE, INLINE_RESTORE,
          # fnxf_xiii_2 (2026-12-28, from FNXF XIII): the late passes' forms out first: the others see the generator's statements
          'interlocked.py --restore', 'byte_loops.py --restore', 'vec_unaligned_loads.py --restore',
          'dead_lr_stores.py --restore',  # fnxf_xiii_2 (2026-12-19, from mf2_nx): the other passes see the generator's return-address stores
          'prefetch_ahead.py --restore',  # fnxf_xiii_2 (2026-12-23, from FNXF XIII-LR): no other pass sees the prefetch statements (put in last)
          'vec_byteswap.py', 'vperm_one_source.py',
          'ro_constants.py',  # fnxf_xiii_2 (2026-11-18, C-1): loads from the image's read-only data folded (main module only)
          'float_loads.py', 'vsel_neon.py', 'vec_neon_forms.py',
          'spin_yields.py',  # fnxf_xiii_2 (2026-11-10): app/spin_yields.txt (before the loop passes, which it reads)
          'spin_waits.py',  # fnxf_xiii_2 (2026-12-31, from fnxf_xiii_lr): app/spin_waits.txt (the vfx-qix-effect workers' waits)
          # fnxf_xiii_2 (2026-11-18): the
          # CPU rounds of sa2/sasrt/marathon, each idempotent.
          'guest_cas.py', 'msr_fences.py',
          'indirect_calls.py',  # fnxf_xiii_2 (2026-11-18): tags every bctrl site (a no-op on the Switch unless REX_INDIRECT_CENSUS_ON); before direct_calls.py
          'direct_calls.py', 'pch_no_volatile.py', 'loop_barriers.py',
          'pch_cold_traps.py',  # fnxf_xiii_2 (2026-11-18, C-8): the trap helper out of line and cold
         
          'loop_locals.py', 'leaf_locals.py',
          'leaf_dead_stores.py',  # fnxf_xiii_2 (2026-11-19): a leaf's write-backs no caller can read (main module only)
          'single_floats.py',  # fnxf_xiii_2 (2026-11-18, C-2): single arithmetic in float where the inputs are proven single (exact)
          'ro_constants_cfg.py',  # fnxf_xiii_2 (2026-11-18, C-1): the float constants behind a label (loop heads)
          'dead_ctx_defs.py',  # fnxf_xiii_2 (2026-11-19): guest register writes nothing can read (main module only)
          # fnxf_xiii_2 (2026-12-19, from mf2_nx): return-address stores nothing reads left out (REX_LR_DEAD; after direct_calls and
          # the locals, before inline_leaves' copies: the calls it reasons about are the __imp__ ones)
          'dead_lr_stores.py',
          'inline_leaves.py', 'store_cards.py', 'inline_memcalls.py',
          # fnxf_xiii_2 (2026-12-28, from FNXF XIII): unaligned vector loads (lvlx / lvrx / vor) as one load, the compiler's
          # inlined byte loops (strcmp, strlen, memcmp, copies) eight bytes at a time, the interlocked loops (lwarx; addi;
          # stwcx.) as one exclusive pair. RENUT_VEC_UNALIGNED=0, FNXF_XIII_2_BYTE_LOOPS=0, FNXF_XIII_2_INTERLOCKED=0 in the
          # environment leave them out.
          'vec_unaligned_loads.py', 'byte_loops.py', 'interlocked.py',
          'rw_log_pch.py',  # fnxf_xiii_2 (2026-11-18): the read / write logging block in the pch (nothing without REX_RW_LOG)
          'split_stores.py',  # fnxf_xiii_2 (2026-12-31, from fnxf_xiii_lr): the state's record and the split (rex/ppc/split.h)
          'draw_skip.py',  # fnxf_xiii_2 (2026-11-19): the draw loop's skip check (main module only)
          # fnxf_xiii_2 (2026-12-23, from FNXF XIII-LR): the prefetch rules of app/config/prefetch_ahead.txt at their guest loads;
          # last, on the statements as the build compiles them. FNXF_XIII_2_PREFETCH_AHEAD=0 in the environment leaves them
          # out (CMake FNXF_XIII_2_PREFETCH_AHEAD OFF compiles them to nothing).
          'prefetch_ahead.py']
# fnxf_xiii_2 (2026-11-18): passes that take their paths as arguments instead of --gen (the pch, or the folder).
# fnxf_xiii_2 (2026-11-18): the image the main module's code was generated from: the disc's default.xex with the title
# update applied (0xF50000 bytes; the unpatched one, 0xF10000, is refused by ro_constants.py). Without the file the
# pass is skipped.
# fnxf_xiii_2 (2026-12-03): the code generator's own dump of it, out/default_image.bin, which build_switch.py has it
# write at every codegen run (REXGLUE_DUMP_IMAGE), so the build needs nothing but the game's own files. It was a
# copy kept beside the project: the same bytes but for the import records (which the code generator's load fills in
# and ro_constants.py leaves alone) and two strings.
RO_IMAGE = os.path.join(os.path.dirname(TOOLS), 'out', 'default_image.bin')
RO_XEX = os.path.join(os.path.dirname(TOOLS), 'app', 'assets', 'default.xex')
POSITIONAL = {'rw_log_pch.py': lambda gen: [os.path.join(gen, f) for f in sorted(os.listdir(gen))
                                              if f.endswith('_pch.h')],
              'ro_constants_cfg.py': lambda gen: (['--gen', gen, '--image', RO_IMAGE, '--xex', RO_XEX]
                                                  if os.path.basename(os.path.normpath(gen)) == 'default'
                                                  and os.path.isfile(RO_IMAGE) else None),
              'pch_cold_traps.py': lambda gen: [os.path.join(gen, f) for f in sorted(os.listdir(gen))
                                                if f.endswith('_pch.h')],
              'ro_constants.py': lambda gen: (['--gen', gen, '--image', RO_IMAGE, '--xex', RO_XEX, '--no-ints']
                                              if os.path.basename(os.path.normpath(gen)) == 'default'
                                              and os.path.isfile(RO_IMAGE) else None),
              INLINE_RESTORE: lambda gen: ['--gen', gen, '--restore'],
              DRAW_SKIP_RESTORE: lambda gen: (['--gen', gen, '--restore']
                                              if os.path.basename(os.path.normpath(gen)) == 'default' else None),
              'draw_skip.py': lambda gen: (['--gen', gen]
                                           if os.path.basename(os.path.normpath(gen)) == 'default' else None),
              # fnxf_xiii_2 (2026-11-19): the dead-register passes, on the main module's tree only (their analysis reads one
              # image); the other trees are given to them as sources, so a function they call keeps everything live.
              'leaf_dead_stores.py': lambda gen: (['--gen', gen, '--image', RO_IMAGE]
                                                  if os.path.basename(os.path.normpath(gen)) == 'default'
                                                  and os.path.isfile(RO_IMAGE) else None),
              'dead_ctx_defs.py': lambda gen: (['--gen', gen, '--image', RO_IMAGE]
                                               if os.path.basename(os.path.normpath(gen)) == 'default'
                                               and os.path.isfile(RO_IMAGE) else None),
              'pch_no_volatile.py': lambda gen: [os.path.join(gen, f) for f in sorted(os.listdir(gen))
                                                 if f.endswith('_pch.h')],
              'loop_barriers.py': lambda gen: [gen],
              # fnxf_xiii_2 (2026-11-18): the census's promotions (app/indirect_promotions.txt; absent = tagging only)
              # (the list is of the main module's sites: the other modules' trees, z0070 ..., are only tagged)
              'indirect_calls.py': lambda gen: ['--gen', gen] + (
                  ['--promote', os.path.join(os.path.dirname(TOOLS), 'app', 'indirect_promotions.txt')]
                  if os.path.basename(os.path.normpath(gen)) == 'default' else []),
              'direct_calls.py': lambda gen: ['--redo', '--gen', gen],
              # FF XIII-2's memcpy / memset (app/src/cpu/fnxf_xiii_2_native_crt.cpp)
              'inline_memcalls.py': lambda gen: ['--gen', gen, '--memcpy', '82B50230', '--memset', '82B4F5C0']}


def hooks_hash():
    """fnxf_xiii_2 (2026-11-18): direct_calls.py depends on the sources too: a new hook anywhere in the app or
    the SDK must run it again. The hash of the set it reads."""
    sys.path.insert(0, TOOLS)
    import direct_calls
    return hashlib.sha256('\n'.join(sorted(direct_calls.hooked())).encode()).hexdigest()


STAMP = 'post_codegen_switch.stamp'


def tree_state(gen):
    """The generated .cpp / .h files: count, latest modification time (ns), total size."""
    count = size = latest = 0
    with os.scandir(gen) as it:
        for e in it:
            if e.is_file() and e.name.endswith(('.cpp', '.h')):
                st = e.stat()
                count += 1
                size += st.st_size
                latest = max(latest, st.st_mtime_ns)
    return {'files': count, 'latest_mtime_ns': latest, 'bytes': size}


def scripts_hash():
    h = hashlib.sha256()
    for name in sorted(PASSES + [os.path.basename(__file__), 'guest_values.py']):
        with open(os.path.join(TOOLS, name.split()[0]), 'rb') as f:
            h.update(name.encode() + b'\0' + f.read())
    # fnxf_xiii_2 (2026-12-23): the prefetch rules and their switch (a changed rule runs the passes again)
    rules = os.path.join(os.path.dirname(TOOLS), 'app', 'config', 'prefetch_ahead.txt')
    if os.path.isfile(rules):
        with open(rules, 'rb') as f:
            h.update(f.read())
    h.update(b'prefetch_ahead_off' if os.environ.get('FNXF_XIII_2_PREFETCH_AHEAD', '1') == '0' else b'')
    # fnxf_xiii_2 (2026-12-28): the passes' environment switches (only a value other than the default)
    for name, default in (('RENUT_VEC_UNALIGNED', '1'), ('RENUT_VEC_SPLAT_LOAD', '1'), ('RENUT_BYTE_LOOPS', '1'),
                          ('FNXF_XIII_2_BYTE_LOOPS', '1'), ('RENUT_INTERLOCKED', '1'), ('FNXF_XIII_2_INTERLOCKED', '1')):
        value = os.environ.get(name, default)
        if value != default:
            h.update(('%s=%s' % (name, value)).encode())
    return h.hexdigest()


def tree_snapshot(gen):
    """fnxf_xiii_2 (2026-12-28, from mf2_nx's of 2026-12-14): every generated .cpp / .h file's content hash and times,
    taken before the passes."""
    snap = {}
    with os.scandir(gen) as it:
        for e in it:
            if e.is_file() and e.name.endswith(('.cpp', '.h')):
                st = e.stat()
                with open(e.path, 'rb') as f:
                    snap[e.path] = (hashlib.sha256(f.read()).digest(), st.st_atime_ns, st.st_mtime_ns)
    return snap


def give_times_back(snap):
    """fnxf_xiii_2 (2026-12-28, from mf2_nx's of 2026-12-14): a file the passes left with the content it had before them
    gets its old times back. inline_leaves.py (--restore at the start, its copies again at the end), edge_census.py,
    the late steps' --restore and others write a file twice to the same content: the new time alone made the Switch build
    compile all of the game's code after any change of the hooked set (in mf2_nx 252 of 252 files, about 30 minutes,
    for some 13 files really changed). A file with its old content and old time is the file the last build compiled;
    any other keeps its new time."""
    kept = 0
    for path, (digest, atime, mtime) in snap.items():
        try:
            st = os.stat(path)
            if st.st_mtime_ns == mtime:
                continue
            with open(path, 'rb') as f:
                if hashlib.sha256(f.read()).digest() != digest:
                    continue
            os.utime(path, ns=(atime, mtime))
            kept += 1
        except OSError:
            continue
    return kept


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--gen', required=True)
    ap.add_argument('--force', action='store_true', help='run the passes even when the stamp says nothing changed')
    a = ap.parse_args()
    stamp_path = os.path.join(a.gen, STAMP)
    want = {'scripts': scripts_hash(), 'hooks': hooks_hash(), 'tree': tree_state(a.gen)}
    if not a.force and os.path.isfile(stamp_path):
        try:
            with open(stamp_path, encoding='utf-8') as f:
                have = json.load(f)
        except (OSError, ValueError):
            have = None
        if have == want:
            print('post_codegen_switch: up to date (nothing generated or changed since the last run; --force to run)')
            return
    # A run that stops half way must not leave a stamp saying it finished.
    if os.path.isfile(stamp_path):
        os.remove(stamp_path)
    # fnxf_xiii_2 (2026-11-19): the other modules' trees, for the dead-register passes (see POSITIONAL)
    parent = os.path.dirname(os.path.normpath(a.gen))
    os.environ['FNXF_XIII_2_DEAD_EXTRA_SOURCES'] = os.pathsep.join(
        os.path.join(parent, d) for d in sorted(os.listdir(parent))
        if os.path.isdir(os.path.join(parent, d)) and d != os.path.basename(os.path.normpath(a.gen)))
    # fnxf_xiii_2 (2026-12-03): said, not silent (build_switch.py always has the image written before this).
    if os.path.basename(os.path.normpath(a.gen)) == 'default' and not os.path.isfile(RO_IMAGE):
        print('post_codegen_switch: no %s (the code generator writes it when REXGLUE_DUMP_IMAGE names it, as '
              'build_switch.py does): ro_constants.py, ro_constants_cfg.py, leaf_dead_stores.py and dead_ctx_defs.py '
              'are skipped' % RO_IMAGE, flush=True)
    snap = tree_snapshot(a.gen)  # fnxf_xiii_2 (2026-12-28): see give_times_back
    for p in PASSES:
        args = POSITIONAL[p](a.gen) if p in POSITIONAL else ['--gen', a.gen] + p.split()[1:]
        if args is None:  # a pass that is not for this tree
            continue
        r = subprocess.run([sys.executable, os.path.join(TOOLS, p.split()[0])] + args)
        if r.returncode != 0:
            give_times_back(snap)
            sys.exit('post_codegen_switch: %s failed (%d)' % (p, r.returncode))
    print('post_codegen_switch: %d files written to the same content got their old times back' % give_times_back(snap))
    # The generated pch must have every pass's definitions (a pass that rewrote the code without its macro breaks the
    # build only much later).
    pchs = [f for f in os.listdir(a.gen) if f.endswith('_pch.h')]
    pch = open(os.path.join(a.gen, pchs[0]), encoding='utf-8').read()
    for macro in ('REX_BSWAP128', 'REX_SHUFFLE_TABLE', 'REX_VPERM1', 'REX_LOAD_F32', 'REX_VSEL', 'REX_SLLV31',
                  'REX_CVT_SCALED', 'REX_VUPKD3D_COLOR', 'REX_CARD', 'REX_SPIN_YIELD', 'REX_GUEST_VOLATILE',
                  'REX_LOOP_BARRIER', 'REX_LOOP_LOCAL', 'REX_LEAF_LOCAL', 'REX_MEMCPY_CONST', 'REX_MSR_FENCE', 'REX_LR_DEAD'):
        if '#define ' + macro not in pch and '#define ' + macro + '(' not in pch:
            sys.exit('post_codegen_switch: the pch has no %s after the passes' % macro)
    with open(stamp_path, 'w', encoding='utf-8') as f:
        json.dump({'scripts': want['scripts'], 'hooks': want['hooks'], 'tree': tree_state(a.gen)}, f)
    print('post_codegen_switch: done (%s)' % ', '.join(PASSES))


if __name__ == '__main__':
    main()
