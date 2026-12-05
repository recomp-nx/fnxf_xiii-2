#!/usr/bin/env python3
"""fnxf_xiii_2 (2026-12-05): the list the boot menu's "Check game files" (Debug settings) compares the assets folder with.

    make_asset_hashes.py <assets folder>

Reads every file under the folder (a copy known to be right: the disc's contents and the title update's files, as the
README's tree has them) and writes <assets folder>/fnxf_xiii_2_hashes.txt: one line a file, as md5sum writes them,
"<MD5>  <path under the folder>" with '/' between folders, sorted by path. The list itself is left out.
Copy the list into /switch/fnxf_xiii-2/assets on the SD card with the files. The Python standard library only.
"""
import hashlib
import os
import sys

LIST_NAME = 'fnxf_xiii_2_hashes.txt'


def md5_of(path):
    h = hashlib.md5()
    with open(path, 'rb') as f:
        while True:
            chunk = f.read(8 << 20)
            if not chunk:
                break
            h.update(chunk)
    return h.hexdigest()


def main():
    if len(sys.argv) != 2 or not os.path.isdir(sys.argv[1]):
        raise SystemExit(__doc__)
    root = os.path.abspath(sys.argv[1])
    files = []
    for folder, dirs, names in os.walk(root):
        dirs.sort()
        for name in names:
            rel = os.path.relpath(os.path.join(folder, name), root).replace(os.sep, '/')
            if rel != LIST_NAME:
                files.append(rel)
    files.sort()
    lines = []
    for i, rel in enumerate(files, 1):
        lines.append('%s  %s\n' % (md5_of(os.path.join(root, rel)), rel))
        print('\r%d / %d files' % (i, len(files)), end='', flush=True)
    print()
    out = os.path.join(root, LIST_NAME)
    with open(out, 'w', encoding='utf-8', newline='\n') as f:
        f.writelines(lines)
    print('%s: %d files' % (out, len(lines)))


if __name__ == '__main__':
    main()
