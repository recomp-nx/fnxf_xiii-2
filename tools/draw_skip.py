#!/usr/bin/env python3
"""fnxf_xiii_2 (2026-11-19): a check in the scene's draw loop sub_82985780 that lets the port leave out the items of a
scene node (fnxf_xiii_2_draw_skip, app/src/cpu/fnxf_xiii_2_half_rate.cpp: far objects while the main thread is over its
budget; a COMPROMISE the user asked for).

The loop walks its sorted items in two places (0x82985848 and 0x82985A10): `lwz r4,16(r29)` reads the item's node,
the item is drawn through its virtual function 1, `lwz r29,20(r29)` goes to the next item. This pass puts

    if (FnxfXiii2SkipNodeDraw(base, REX_LOAD_U32(r29.u32 + 16))) goto fnxf_draw_skip_N;

in front of the first and the label `fnxf_draw_skip_N:;` in front of the second, so a skipped item is passed over as
if it were not in the list (its node is not announced, nothing of it is set). Without the port's function saying
yes the loop is the game's own.

  python tools/draw_skip.py --gen app/generated/default            (idempotent)
  python tools/draw_skip.py --gen app/generated/default --restore  (takes the lines out again: run before the passes
                                                                    that read the guest instructions)
"""
import glob
import os
import sys

MARK = '  // fnxf_xiii_2: tools/draw_skip.py'
DECL = 'extern "C" bool FnxfXiii2SkipNodeDraw(const unsigned char* base, unsigned node) noexcept;' + MARK
HEAD = 'DEFINE_REX_FUNC(sub_82985780) {'


def main():
    args = sys.argv[1:]
    gen = args[args.index('--gen') + 1]
    restore = '--restore' in args
    for path in sorted(glob.glob(os.path.join(gen, '*_recomp.*.cpp'))):
        text = open(path, encoding='utf-8').read()
        if HEAD not in text:
            continue
        lines = [l for l in text.split('\n') if not l.endswith(MARK)]
        if not restore:
            start = lines.index(HEAD)
            end = next(i for i in range(start, len(lines)) if lines[i] == '}')
            reads = [i for i in range(start, end) if lines[i] == '\t// lwz r4,16(r29)']
            nexts = [i for i in range(start, end) if lines[i] == '\t// lwz r29,20(r29)']
            if len(reads) != 2 or len(nexts) != 2 or not (reads[0] < nexts[0] < reads[1] < nexts[1]):
                sys.exit('draw_skip: sub_82985780 does not look as expected (%d item reads, %d next-item loads)'
                         % (len(reads), len(nexts)))
            # from the bottom up, so the indices above stay right
            for n, (r, x) in reversed(list(enumerate(zip(reads, nexts), 1))):
                lines.insert(x, 'fnxf_draw_skip_%d:;%s' % (n, MARK))
                lines.insert(r, '\tif (FnxfXiii2SkipNodeDraw(base, REX_LOAD_U32(r29.u32 + 16))) goto fnxf_draw_skip_%d;%s'
                             % (n, MARK))
            lines.insert(start, DECL)
        new = '\n'.join(lines)
        if new != text:
            open(path, 'w', encoding='utf-8', newline='\n').write(new)
        print('draw_skip: %s in %s' % ('taken out of' if restore else 'the two checks are in', os.path.basename(path)))
        return
    print('draw_skip: sub_82985780 is not in this tree')


if __name__ == '__main__':
    main()
