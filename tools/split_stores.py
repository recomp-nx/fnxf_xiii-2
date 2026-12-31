#!/usr/bin/env python3
"""fnxf_xiii_2 (2026-12-31, from fnxf_xiii_lr): the generated code's part of the split (NOTES.md, rex/ppc/split.h).

The game's drawing half runs on a thread of its own on a second window of the game's memory, whose heap and data are a copy.
A store of the drawing has to reach both copies. The stores that mark a store card do it in their macros (tools/store_cards.py:
REX_THROUGH in the _C and _CB forms); here the others outside the stack:
    REX_STORE_U32(ctx.r3.u32 + 0, x);      ->  REX_STORE_U32_T(...)          (its card is a later store's: store_cards.py's groups)
    REX_CARD(ea), simde_mm_store_si128((simde__m128i*)REX_RAW_ADDR(ea), v);  ->  REX_VEC_STORE_C(simde_mm_store_si128, (simde__m128i*), ea, v);
    REX_CARD(ea), memset((void*)REX_RAW_ADDR(ea), 0, 128);                   ->  the same, and REX_THROUGH(ea, 128);
and in the functions of the D3D device (82847600-8286BF50), their inlined copies too, a line after the prologue: the main thread, come here while the
drawing still runs, waits for it first (REX_SPLIT_DEVICE).
Runs after store_cards.py, byte_loops.py and interlocked.py. Idempotent; --restore takes it out (before the other passes).
  python tools/split_stores.py --gen app/generated [--restore] [--check]
"""
import argparse
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import store_cards as sc

PLAIN = re.compile(r'\b(REX_STORE_(?:D_)?U(?:8|16|32|64))\(')
VEC = re.compile(r'^(\s*)REX_CARD\(ea\), (simde_mm_store_\w+)\((\([\w ]+\*\))REX_RAW_ADDR\(ea\), (.*)\);(\s*)$')
VEC_BACK = re.compile(r'REX_VEC_STORE_C\((simde_mm_store_\w+), (\([\w ]+\*\)), ea, (.*)\);(\s*)$', re.M)
DCBZ = re.compile(r'^(\s*)(REX_CARD\(ea\), memset\(\(void\*\)REX_RAW_ADDR\(ea\), 0, (32|128)\);)(\s*)$')
# (the second form: a caller's file's own copy of a tiny function, tools/inline_leaves.py)
FUNC = re.compile(r'^(?:DEFINE_REX_FUNC\(|static inline void inl_)sub_([0-9A-F]{8})(?:\) \{|\(PPCContext)')
THROUGH = re.compile(r' REX_THROUGH\(ea, \d+\);')
DEVICE = '\tREX_SPLIT_DEVICE();\n'
# ( its stores may be to the device: they mark its lines for the renderer's capture)
STORES = '\tREX_DEVICE_STORES();\n'
# The engine's own that write shader constants straight into the device.
DEVICE_MORE = (
    0x82888670, 0x82888720)
# And those that write its fetch constants (found in the two recordings of whole frames).
DEVICE_WRITERS = (
    0x82518910, 0x825189D0, 0x8295E7B8, 0x8295FC10)
# And those that write the shader constants without Direct3D (found by their code: a mask shifted into place and added to the device's first two words):
# their stores go to the record of the state in the device's place (rex/ppc/split.h).
RECORD_WRITERS = (
    0x8251A928, 0x8251B828, 0x8255F5E0, 0x8255F768, 0x825B5C80, 0x825B6A78, 0x825B7B78, 0x825B8000, 0x825B8190, 0x825B8208,
    0x825B8260, 0x825B82D8, 0x825B8350, 0x825B83A8, 0x825B8400, 0x825B8458, 0x825B84D0, 0x825B8548, 0x825B85C0, 0x825B8638,
    0x825B86B0, 0x825BF2D0, 0x8270FFD0, 0x82712DE8, 0x82713F40, 0x82715C00, 0x82716090, 0x82716B58, 0x828887F0, 0x82888988,
    0x82888C50, 0x82888E20, 0x82895120, 0x82895208, 0x8289FDB8, 0x8294D7A0, 0x8294D8E0, 0x8294DAC8, 0x8294DB40, 0x8294DBD0,
    0x8294DC48, 0x8294DCD8, 0x8294DD38, 0x8295FD58, 0x82971798, 0x82971860, 0x82971C30, 0x829720F8, 0x82972478, 0x829727B8,
    0x8297A8D8, 0x8297AE80, 0x8297B3E0, 0x8297C428, 0x8297C850, 0x8297DCF8, 0x82981298, 0x82992928, 0x82993520, 0x82994710,
    0x829947D0, 0x829948A8, 0x82994AE0, 0x82996080, 0x829960E0, 0x82999018, 0x8299C608, 0x829A2BC8, 0x829A2CD0, 0x829A4890,
    0x829B2B00, 0x829B7280, 0x829BC758, 0x829C0458, 0x829C13A0, 0x829C1438, 0x829C15C0, 0x829C1740, 0x829C1BA8, 0x829C1DA8,
    0x829C21A8, 0x829C2680, 0x829C2A50, 0x829C2F08, 0x829C3FF0, 0x829C4248, 0x829C4C08)
RECORD = '\tREX_RECORD_STORES();\n'
# Those of them that change a texture's fetch constant (they read it first): the loads of its words are the record's too. By the word's place in the
# device (0x480 to 0x77F), or every load where the code works the place out itself.
RECORD_READERS = (
    0x8251A928, 0x8251B828, 0x825B5C80, 0x825B6A78, 0x825BF2D0, 0x8270FFD0, 0x82712DE8, 0x82888E20, 0x8289FDB8, 0x8295FD58,
    0x829727B8, 0x8297C428, 0x8297C850, 0x82994710, 0x829C15C0, 0x829C2F08, 0x829C3FF0)
RECORD_READERS_ALL = (
    0x8251A928, 0x8295FD58, 0x82972478, 0x8297AE80, 0x8297B3E0, 0x8297C428, 0x8297C850, 0x829A2BC8, 0x829A2CD0, 0x829C0458)
LOAD = re.compile(r'\bREX_LOAD_(U(?:8|16|32|64))\((?!ctx\.r1\.)([^()]*)\)')


def record_load(m, every):
    at = re.search(r'\+ (\d+)$', m.group(2))
    if not every and not (at and 0x480 <= int(at.group(1)) < 0x780):
        return m.group(0)
    return 'REX_LOAD_%s_R(%s)' % (m.group(1), m.group(2))
DEVICE_BEGIN, DEVICE_END = 0x82847600, 0x8286BF50  # (8286E2C0 is text: Unicode to Shift-JIS)


def restore_text(text):
    text = re.sub(r'\b(REX_STORE_(?:D_)?U(?:8|16|32|64))_T\(', r'\1(', text)
    text = VEC_BACK.sub(r'REX_CARD(ea), \1(\2REX_RAW_ADDR(ea), \3);\4', text)
    return THROUGH.sub('', text).replace(DEVICE, '').replace(STORES, '').replace(RECORD, '').replace('8_R(', '8(').replace('16_R(', '16(').replace('32_R(', '32(').replace('64_R(', '64(')


def convert(text, counts):
    lines = text.split('\n')
    out = []
    device = writer = record = in_record = every = False
    for k, line in enumerate(lines):
        m = FUNC.match(line)
        if m:
            address = int(m.group(1), 16)
            device = DEVICE_BEGIN <= address < DEVICE_END or address in DEVICE_MORE
            device = writer = device or address in DEVICE_WRITERS
            record = address in RECORD_WRITERS
            in_record = address in RECORD_READERS or address in RECORD_READERS_ALL
            every = address in RECORD_READERS_ALL
        if in_record and 'REX_LOAD_U' in line and not sc.INSN.match(line):
            line = LOAD.sub(lambda m: record_load(m, every), line)
        if sc.INSN.match(line):
            out.append(line)
            continue
        if 'REX_CARD(ea), ' in line:
            v, z = VEC.match(line), DCBZ.match(line)
            if v:
                out.append('%sREX_VEC_STORE_C(%s, %s, ea, %s);%s' % v.groups())
                counts['vector'] += 1
            elif z:
                out.append('%s%s REX_THROUGH(ea, %s);%s' % (z.group(1), z.group(2), z.group(3), z.group(4)))
                counts['dcbz'] += 1
            else:
                sys.exit('ERROR (post-codegen patch): split_stores: a card in a form not known: %s' % line.strip()[:200])
            continue
        if 'simde_mm_store_si128((simde__m128i*)REX_RAW_ADDR(' in line and not sc.stack_ea(lines, k):
            sys.exit('ERROR (post-codegen patch): split_stores: a vector store without a card outside the stack: %s' % line.strip()[:200])
        parts, pos = [], 0
        for m in PLAIN.finditer(line):
            if sc.stack_arg(sc.first_arg(line, m.end()), lines, k):
                counts['stack'] += 1
                continue
            parts += [line[pos:m.start()], m.group(1) + '_T(']
            pos = m.end()
            counts['plain'] += 1
        out.append(''.join(parts) + line[pos:])
        if writer and line.strip() == 'REX_FUNC_PROLOGUE();':
            if device:
                out.append(DEVICE.rstrip('\n'))
                counts['device'] += 1
            out.append(STORES.rstrip('\n'))
            device = writer = False
        elif record and line.strip() == 'REX_FUNC_PROLOGUE();':
            out.append(RECORD.rstrip('\n'))
            counts['record'] += 1
            record = False
    return '\n'.join(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--gen', required=True)
    ap.add_argument('--restore', action='store_true')
    ap.add_argument('--check', action='store_true')
    a = ap.parse_args()
    counts = dict.fromkeys(('plain', 'vector', 'dcbz', 'stack', 'device', 'record'), 0)
    changed = 0
    for path in sc.files(a.gen):
        text = open(path, encoding='utf-8').read()
        new = restore_text(text)
        if not a.restore:
            new = convert(new, counts)
        if new != text:
            changed += 1
            if not a.check:
                open(path, 'w', encoding='utf-8', newline='\n').write(new)
    print('split_stores: %s, %d files changed%s' % (', '.join('%s %d' % x for x in counts.items()), changed, ' (check)' if a.check else ''))
    if not a.restore and not a.check and not counts['plain']:
        sys.exit('ERROR (post-codegen patch): split_stores: no store found')


if __name__ == '__main__':
    main()
