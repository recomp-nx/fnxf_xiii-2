#!/usr/bin/env python3
"""fnxf_xiii_2 (2026-12-31, from fnxf_xiii_lr): a blocking wait at the head of the game's "wait until the word is non-zero" polling loops
(post-codegen pass).

The four vfx-qix-effect workers wait for their barrier's count (+32) inside sub_828BADA0 with a pure polling loop
(lwz, cmplwi 0, beq back to the lwz). On the 360 six hardware threads; on the Switch they keep three cores busy for
nothing (the main menu: about 55 % of a core each, 85 % of cores 0-2 in all; the CPU profiler, which pauses every
thread every 2 ms, hid it). Each listed loop head gets RexWaitWhileZero(base, <the loop's address>) before its load:
the thread sleeps in the kernel's address arbiter until the word is non-zero (the barrier's arm stores it and wakes
the waiters, fnxf_xiii_2_spin_barrier.cpp; a 1 ms time-out covers a writer that does not wake), then the game's loop
reads it and leaves as before. A head whose code is not that pattern is left alone and reported.

fnxf_xiii_2: and a wake after the stores that set the word. The workers' loops wait for a count that
the barrier's arm stores, but sub_828BADA0 also arms its barriers itself (an inline copy of the arm: CAS +48, then
"stw r18,32(rN)"), which woke nobody: those waits slept until the 1 ms time-out (8 a frame at a 26 fps place, the main
thread waiting about 5 ms a frame for the vfx workers). Every 32-bit store in the loop's function to the address the
loop reads (the same expression: the same register and offset) gets RexWakeAddress(base, <the address>) after it.

The heads are listed in app/spin_waits.txt (guest addresses, one a line, '#' comments). Idempotent.
  python tools/spin_waits.py --gen app/generated/default
"""
import argparse
import os
import re
import sys

MACRO = '''
// fnxf_xiii_2 (2026-12-31, tools/spin_waits.py): a blocking wait at the head of a guest polling loop (app/spin_waits.txt).
extern "C" void RexWaitWhileZero(uint8_t *base, uint32_t ea);
// fnxf_xiii_2 (2026-12-31, tools/spin_waits.py): wakes the waits on a word after a guest store sets it.
extern "C" void RexWakeAddress(uint8_t *base, uint32_t ea);
'''
FUNC = re.compile(r'^DEFINE_REX_FUNC\((sub_[0-9A-F]{8})\)')
STORE = re.compile(r'^\tREX_STORE_U32(?:_C)?\((.+?), (?:ctx\.)?r\d+\.u32\);$')


def func_of(lines, i):
    for j in range(i, -1, -1):
        m = FUNC.match(lines[j])
        if m:
            return m.group(1)
    return None


LOAD = re.compile(r'^\t(?:ctx\.|ll_)?r(\d+)\.u64 = REX_LOAD_U32\((.+)\);$')
CMP = re.compile(r'^\tcr(\d)\.compare<uint32_t>\((?:ctx\.|ll_)?r(\d+)\.u32, 0, xer\);$')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--gen', required=True)
    a = ap.parse_args()
    lst = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(a.gen))), 'spin_waits.txt')
    heads = set()
    if os.path.isfile(lst):
        for line in open(lst, encoding='utf-8'):
            line = line.split('#')[0].strip()
            if line:
                heads.add(line.upper().replace('0X', ''))
    if not heads:
        print('spin_waits: no heads listed')
        return 0
    found, refused = set(), set()
    wakes = 0
    for f in sorted(os.listdir(a.gen)):
        if not f.endswith('.cpp'):
            continue
        p = os.path.join(a.gen, f)
        text = open(p, encoding='utf-8').read()
        if not any('loc_' + h + ':' in text for h in heads):
            continue
        lines = text.split('\n')
        out = []
        changed = False
        wake_eas = {}
        for i, line in enumerate(lines):
            if line.strip() == 'REX_SPIN_YIELD();' and any(l[:4] == 'loc_' and l[4:12] in heads for l in lines[max(0, i - 2):i]):
                changed = True  # (tools/spin_yields.py's of before: this loop sleeps now)
                continue
            out.append(line)
            m = re.match(r'^loc_([0-9A-F]{8}):$', line)
            if not (m and m.group(1) in heads):
                continue
            head = m.group(1)
            # the loop's lines after the label, comments skipped: the load, the compare with 0, "if (crN.eq) goto head;"
            body = [l for l in lines[i + 1:i + 12] if not l.strip().startswith(('//', 'REX_LOOP_BARRIER', 'REX_SPIN_YIELD'))]
            if body and body[0].strip().startswith('RexWaitWhileZero('):
                found.add(head)  # done before
                done = re.match(r'^\tRexWaitWhileZero\(base, (.+)\);$', body[0])
                if done:
                    wake_eas.setdefault(func_of(lines, i), set()).add(done.group(1))
                continue
            ld = LOAD.match(body[0]) if len(body) > 2 else None
            cm = CMP.match(body[1]) if ld else None
            ok = (ld and cm and cm.group(2) == ld.group(1) and
                  body[2].strip() == 'if (cr%s.eq) goto loc_%s;' % (cm.group(1), head))
            if not ok:
                refused.add(head)
                continue
            out.append('\tRexWaitWhileZero(base, %s);' % ld.group(2))
            found.add(head)
            changed = True
            wake_eas.setdefault(func_of(lines, i), set()).add(ld.group(2))
        # the stores to a waited word in the loop's function: a wake after each
        if wake_eas:
            lines, out = out, []
            current = None
            for line in lines:
                m = FUNC.match(line)
                if m:
                    current = m.group(1)
                out.append(line)
                st = STORE.match(line)
                if st and current in wake_eas and st.group(1) in wake_eas[current]:
                    wake = '\tRexWakeAddress(base, %s);' % st.group(1)
                    out.append(wake)
                    changed = True
                    wakes += 1
            # idempotent: a wake already there is not doubled
            dedup = []
            for line in out:
                if dedup and line == dedup[-1] and line.strip().startswith('RexWakeAddress('):
                    continue
                dedup.append(line)
            out = dedup
        if changed and '\n'.join(out) != text:
            open(p, 'w', encoding='utf-8', newline='\n').write('\n'.join(out))
    for f in os.listdir(a.gen):
        if f.endswith('_pch.h'):
            p = os.path.join(a.gen, f)
            text = open(p, encoding='utf-8').read()
            if 'RexWakeAddress' not in text:
                open(p, 'w', encoding='utf-8', newline='\n').write(text.rstrip('\n') + '\n' + MACRO)
    missing = sorted(heads - found - refused)
    print('spin_waits: %d wakes after stores' % wakes)
    print('spin_waits: %d of %d loop heads%s%s' % (len(found), len(heads),
          ('; not the pattern (left alone): ' + ' '.join(sorted(refused))) if refused else '',
          ('; not found: ' + ' '.join(missing)) if missing else ''))
    return 0


if __name__ == '__main__':
    sys.exit(main())
