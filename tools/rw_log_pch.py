#!/usr/bin/env python3
"""fnxf_xiii_2 (2026-11-18): read / write logging of the generated code's guest memory accesses, for one diagnostic
(app/src/cpu/fnxf_xiii_2_rw_log.cpp: which memory two objects' scene submissions share). Appends a block to the generated
pch that, ONLY when the build defines REX_RW_LOG (app/CMakeLists.txt: app/rw_log_on.txt exists), redefines the load,
store and raw-address macros to report their address first while g_rex_rw_log is set. Without REX_RW_LOG the block
is nothing. Idempotent.

  python tools/rw_log_pch.py app/generated/default/<project>_pch.h
"""
import sys

MARKER = '// fnxf_xiii_2: guest read / write logging (tools/rw_log_pch.py)'
BLOCK = MARKER + r'''
#if defined(REX_RW_LOG)
extern "C" unsigned char g_rex_rw_log;
extern "C" void RexRwLogRead(unsigned ea) noexcept;
extern "C" void RexRwLogWrite(unsigned ea) noexcept;
extern "C" void RexRwLogWriteHost(const void* host, const unsigned char* base) noexcept;
#define REX_RW_R(x) ({ const u32 rex_rw_ea_ = (u32)(x); if (g_rex_rw_log) [[unlikely]] RexRwLogRead(rex_rw_ea_); rex_rw_ea_; })
#define REX_RW_W(x) ({ const u32 rex_rw_ea_ = (u32)(x); if (g_rex_rw_log) [[unlikely]] RexRwLogWrite(rex_rw_ea_); rex_rw_ea_; })
#undef REX_RAW_ADDR
#define REX_RAW_ADDR(x) (base + REX_RW_R(x) + REX_PHYS_HOST_OFFSET(x))
#undef REX_LOAD_U8
#undef REX_LOAD_U16
#undef REX_LOAD_U32
#undef REX_LOAD_U64
#define REX_LOAD_U8(x) (*(REX_GUEST_VOLATILE u8*)(base + REX_RW_R(x) + REX_PHYS_HOST_OFFSET(x)))
#define REX_LOAD_U16(x) __builtin_bswap16(*(REX_GUEST_VOLATILE u16*)(base + REX_RW_R(x) + REX_PHYS_HOST_OFFSET(x)))
#define REX_LOAD_U32(x) __builtin_bswap32(*(REX_GUEST_VOLATILE u32*)(base + REX_RW_R(x) + REX_PHYS_HOST_OFFSET(x)))
#define REX_LOAD_U64(x) __builtin_bswap64(*(REX_GUEST_VOLATILE u64*)(base + REX_RW_R(x) + REX_PHYS_HOST_OFFSET(x)))
#undef REX_STORE_U8
#undef REX_STORE_U16
#undef REX_STORE_U32
#undef REX_STORE_U64
#define REX_STORE_U8(x, y)  (*(REX_GUEST_VOLATILE u8*)(base + REX_RW_W(x) + REX_PHYS_HOST_OFFSET(x)) = (y))
#define REX_STORE_U16(x, y) (*(REX_GUEST_VOLATILE u16*)(base + REX_RW_W(x) + REX_PHYS_HOST_OFFSET(x)) = __builtin_bswap16(y))
#define REX_STORE_U32(x, y) (*(REX_GUEST_VOLATILE u32*)(base + REX_RW_W(x) + REX_PHYS_HOST_OFFSET(x)) = __builtin_bswap32(y))
#define REX_STORE_U64(x, y) (*(REX_GUEST_VOLATILE u64*)(base + REX_RW_W(x) + REX_PHYS_HOST_OFFSET(x)) = __builtin_bswap64(y))
#undef REX_LOAD_D_U8
#undef REX_LOAD_D_U16
#undef REX_LOAD_D_U32
#undef REX_LOAD_D_U64
#define REX_LOAD_D_U8(r, d) REX_LOAD_U8((u32)(r) + (d))
#define REX_LOAD_D_U16(r, d) REX_LOAD_U16((u32)(r) + (d))
#define REX_LOAD_D_U32(r, d) REX_LOAD_U32((u32)(r) + (d))
#define REX_LOAD_D_U64(r, d) REX_LOAD_U64((u32)(r) + (d))
#undef REX_STORE_D_U8
#undef REX_STORE_D_U16
#undef REX_STORE_D_U32
#undef REX_STORE_D_U64
#define REX_STORE_D_U8(r, d, y) REX_STORE_U8((u32)(r) + (d), y)
#define REX_STORE_D_U16(r, d, y) REX_STORE_U16((u32)(r) + (d), y)
#define REX_STORE_D_U32(r, d, y) REX_STORE_U32((u32)(r) + (d), y)
#define REX_STORE_D_U64(r, d, y) REX_STORE_U64((u32)(r) + (d), y)
#undef REX_LOAD_F32
#undef REX_LOAD_D_F32
#define REX_LOAD_F32(x) std::bit_cast<float>(u32(REX_LOAD_U32(x)))
#define REX_LOAD_D_F32(r, d) std::bit_cast<float>(u32(REX_LOAD_D_U32(r, d)))
// vector stores: the address they are given is a host pointer (base + ea)
#define simde_mm_store_si128(p, v) (g_rex_rw_log ? RexRwLogWriteHost((const void*)(p), base) : (void)0, (simde_mm_store_si128)((p), (v)))
#define simde_mm_storeu_si128(p, v) (g_rex_rw_log ? RexRwLogWriteHost((const void*)(p), base) : (void)0, (simde_mm_storeu_si128)((p), (v)))
#endif  // REX_RW_LOG
'''


def main():
    paths = [a for a in sys.argv[1:] if not a.startswith('--')]
    if not paths:
        sys.exit(__doc__)
    for path in paths:
        text = open(path, encoding='utf-8').read()
        if MARKER in text:
            head = text[:text.index(MARKER)]
            end = '#endif  // REX_RW_LOG\n'
            tail = text[text.index(end, text.index(MARKER)) + len(end):]
            new = head + BLOCK + tail
        else:
            new = text.rstrip('\n') + '\n\n' + BLOCK
        if new != text:
            open(path, 'w', encoding='utf-8', newline='\n').write(new)
        print('rw_log_pch: the logging block is in %s' % path)


if __name__ == '__main__':
    main()
