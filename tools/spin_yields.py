#!/usr/bin/env python3
"""fnxf_xiii_2 (2026-11-10): a yield at the head of the game's pure polling loops (post-codegen pass).

A pure polling loop is a load, a compare with an immediate and a branch back to the load (`while (obj->n == 0) {}`):
on the 360 another of its six hardware threads changes the word. On the Switch the waiter can hold the core the
writer needs (FF XIII-2's four vfx-qix-effect workers wait so on their barrier's count inside sub_828BADA0, three
cores between them and the main and render threads: the title screen at 17-18 fps, cores 1 and 2 busy; the CPU
profiler, which pauses every thread every 2 ms, hid it). Each listed loop head gets REX_SPIN_YIELD() (the pch:
RexSpinYield(), the app's: the core to any other thread, then the loop reads again), so a wait that ends at once
costs one yield and a long one leaves the core to the others.

The heads are listed per game in app/spin_yields.txt (guest addresses, one a line, '#' comments), found with
tools/pure_spins.py on the image. Idempotent.
  python tools/spin_yields.py --gen app/generated/default
"""
import argparse
import os
import re
import sys

MACRO = '''
// fnxf_xiii_2 (2026-11-10, tools/spin_yields.py): a yield at the head of a guest polling loop (app/spin_yields.txt).
#ifndef REX_SPIN_YIELD
extern "C" void RexSpinYield();
#define REX_SPIN_YIELD() RexSpinYield()
#endif
'''


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--gen', required=True)
    a = ap.parse_args()
    lst = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(a.gen))), 'spin_yields.txt')
    heads = set()
    if os.path.isfile(lst):
        for line in open(lst, encoding='utf-8'):
            line = line.split('#')[0].strip()
            if line:
                heads.add(line.upper().replace('0X', ''))
    found = set()
    for f in sorted(os.listdir(a.gen)):
        if not f.endswith('.cpp'):
            continue
        p = os.path.join(a.gen, f)
        text = open(p, encoding='utf-8').read()
        if 'loc_' not in text:
            continue
        lines = text.split('\n')
        out = []
        changed = False
        i = 0
        while i < len(lines):
            line = lines[i]
            out.append(line)
            m = re.match(r'^loc_([0-9A-F]{8}):$', line)
            if m and m.group(1) in heads:
                found.add(m.group(1))
                # fnxf_xiii_2 (2026-12-28): exactly one. loop_barriers.py puts its line between the label and the yield, so
                # the next line alone did not show it: every run of the passes added another (four a turn by now).
                k = i + 1
                head = []
                while k < len(lines) and re.match(r'^\s*REX_(?:SPIN_YIELD|LOOP_BARRIER\w*)\(\);$', lines[k]):
                    if lines[k].strip() != 'REX_SPIN_YIELD();' or lines[k] not in head:
                        head.append(lines[k])
                    k += 1
                if '\tREX_SPIN_YIELD();' not in head:
                    head.insert(0, '\tREX_SPIN_YIELD();')
                if head != lines[i + 1:k]:
                    changed = True
                out.extend(head)
                i = k
                continue
            i += 1
        if changed:
            open(p, 'w', encoding='utf-8', newline='\n').write('\n'.join(out))
    pchs = [f for f in os.listdir(a.gen) if f.endswith('_pch.h')]
    for f in pchs:
        p = os.path.join(a.gen, f)
        text = open(p, encoding='utf-8').read()
        if '#define REX_SPIN_YIELD' not in text:
            open(p, 'w', encoding='utf-8', newline='\n').write(text.rstrip('\n') + '\n' + MACRO)
    missing = sorted(heads - found)
    print('spin_yields: %d of %d loop heads%s' % (len(found), len(heads),
                                                   ('; not found: ' + ' '.join(missing)) if missing else ''))
    return 0


if __name__ == '__main__':
    sys.exit(main())
