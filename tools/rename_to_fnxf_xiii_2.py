#!/usr/bin/env python3
"""fnxf_xiii_2 (2026-11-09): renamed the FNXF XIII project copy this project started from to FNXF XIII-2, once
(already run; kept as the record of the rules).

    python3 tools/rename_to_fnxf_xiii_2.py [--dry-run]

    <old> -> <old>_2, <OLD> -> <OLD>_2, FnxfXiii -> FnxfXiii2 (in identifiers, cvars, comments), the title
    "FNXF XIII" -> "FNXF XIII-2", and in file and folder names the same (<old> = the FNXF XIII project's short name).
The SD card folder and the NRO are named fnxf_xiii-2 (a C name cannot hold the hyphen): set where they are named.
Skipped: _claude/, out/, app/generated/, app/assets/, pgo/, __pycache__/, and files that are not text.
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SELF = os.path.abspath(__file__)
SKIP = {'_claude', 'out', 'pgo', '__pycache__', '.git', '_to_delete'}
SKIP_PATHS = {os.path.join('app', 'generated'), os.path.join('app', 'assets')}
OLD = 'fnxf' + '_xiii'  # split, so this file reads the same after the rename
RULES = [
    (re.compile(OLD + r'(?!_2)'), OLD + '_2'),
    (re.compile(OLD.upper() + r'(?!_2)'), OLD.upper() + '_2'),
    (re.compile('Fnxf' + 'Xiii' + r'(?!2)'), 'Fnxf' + 'Xiii2'),
    (re.compile('FNXF' + r' XIII(?!-2)'), 'FNXF' + ' XIII-2'),
]


def renamed(s):
    for rx, new in RULES:
        s = rx.sub(new, s)
    return s


def main():
    dry = '--dry-run' in sys.argv
    files = changed = 0
    moves = []
    for dp, dns, fns in os.walk(ROOT):
        rel = os.path.relpath(dp, ROOT)
        dns[:] = [d for d in dns if d not in SKIP and os.path.normpath(os.path.join(rel, d)) not in SKIP_PATHS]
        for d in dns:
            if renamed(d) != d:
                moves.append(os.path.join(dp, d))
        for f in fns:
            p = os.path.join(dp, f)
            if os.path.abspath(p) == SELF:
                continue
            data = open(p, 'rb').read()
            text = None
            if b'\0' not in data[:65536]:
                try:
                    text = data.decode('utf-8')
                except UnicodeDecodeError:
                    pass
            files += 1
            if text is not None and renamed(text) != text:
                changed += 1
                if not dry:
                    open(p, 'wb').write(renamed(text).encode('utf-8'))
            if renamed(f) != f:
                moves.append(p)
    for p in sorted(moves, key=len, reverse=True):  # deepest first
        d, n = os.path.split(p)
        target = os.path.join(d, renamed(n))
        if os.path.exists(target):
            print('skip (exists)', os.path.relpath(target, ROOT))
            continue
        print('rename', os.path.relpath(p, ROOT), '->', renamed(n))
        if not dry:
            os.rename(p, target)
    print(f'{files} files, {changed} changed, {len(moves)} renamed')


if __name__ == '__main__':
    main()
