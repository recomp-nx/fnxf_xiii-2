// fnxf_xiii_2 (2026-12-30): Direct3D's state setters as our own code. They work in place: the state's words stay where the D3DDevice has them, so what else
// writes or reads there needs nothing told. Each does exactly what the game's function does (_claude/d3d_1230/test compares them), but for packets into the
// console's ring. The words lie in our own record of the state, not in the device (rex/ppc/split.h: g_state, and how the two are kept together); a line of
// it is marked for the renderer only when a word of it became another.
#pragma once
#include <bit>
#include <cstdint>
#include <cstring>
#include <initializer_list>

#include <rex/ppc/split.h>

namespace fnxf_xiii_2::native_device {

inline void Changed(const void *at) {  // (nothing for a word that is not the record's: the library's private ones, a device without a record)
  const uintptr_t offset = uintptr_t(at) - uintptr_t(rex::split::g_state);
  if (offset < rex::split::kDeviceAreaBytes) rex::split::NoteState(uint32_t(offset));
}
// The state's words of the device at 'device' (its host address): the record's, up to date, or the device's own.
inline uint8_t *State(uint8_t *device, uint32_t va) {
  if (va != rex::split::g_device_area) [[unlikely]] return device;
  if (rex::split::g_device_touched) [[unlikely]] rex::split::TakeDevice();
  return rex::split::g_state;
}

// The float constants (from + 0x780 the vertex shader's, from + 0x1780 the pixel shader's; a bit for four registers in the marks at + 0 and + 8, bit 63
// the first four). The renderer takes the marked groups with each draw. The engine sets most of them to what they hold already, so a group is
// marked only when one of its registers became another. g_unsent: groups that became another without a mark (a shader's own constants take
// theirs away): marked when they are set again, whatever they hold.
inline uint64_t g_unsent[2] = {};
inline uint64_t GroupsOf(uint32_t reg, uint32_t count) {
  const uint32_t first = reg >> 2, last = (reg + count - 1) >> 2;
  if (!count || first > 63) return 0;
  return (~0ull >> first) & (last >= 63 ? ~0ull : ~(~0ull >> (last + 1)));
}
// Registers written into the state; the groups to mark. 'from' as they lie in the game's memory.
inline uint64_t WriteConstants(uint8_t *state, bool pixel, uint32_t reg, const uint8_t *from, uint32_t count) {
  uint8_t *const to = state + 0x780 + (pixel ? 0x1000 : 0) + reg * 16;
  uint64_t changed = 0;
  for (uint32_t i = 0; i < count; ++i) {
    uint64_t n[2], o[2];
    std::memcpy(n, from + i * 16, 16);
    std::memcpy(o, to + i * 16, 16);
    if ((n[0] ^ o[0]) | (n[1] ^ o[1])) {
      std::memcpy(to + i * 16, n, 16);
      Changed(to + i * 16);
      if (reg + i < 256) changed |= (1ull << 63) >> ((reg + i) >> 2);
    }
  }
  if (g_unsent[pixel]) [[unlikely]] {
    const uint64_t touched = GroupsOf(reg, count);
    changed |= g_unsent[pixel] & touched;
    g_unsent[pixel] &= ~touched;
  }
  return changed;
}

// A word as the game keeps it.
struct Word {
  uint32_t raw;
  operator uint32_t() const { return __builtin_bswap32(raw); }
  Word &operator=(uint32_t v) {
    v = __builtin_bswap32(v);
    if (raw != v)
      Changed(this);
    raw = v;
    return *this;
  }
  Word &operator=(const Word &o) { return *this = uint32_t(o); }
  Word &operator|=(uint32_t v) { return *this = *this | v; }
  Word &operator&=(uint32_t v) { return *this = *this & v; }
};
struct Mark {
  uint64_t raw;
  Mark &operator|=(uint64_t v) { raw |= __builtin_bswap64(v); return *this; }
  Mark &operator&=(uint64_t v) { raw &= __builtin_bswap64(v); return *this; }
};

struct Record {  // the D3DDevice
  static constexpr uint32_t kFetch = 0x480, kFetchEnd = 0x780, kWords = 0x2780, kWordsEnd = 0x3500;
  uint8_t *const device, *const state;
  Word *const fetch;              // 32 fetch constants of six words
  Mark *const constant_marks;     // + 0, + 8: float constants, vertex and pixel, a bit for four
  Mark *const marks;              // + 0x10 to + 0x28
  Record(uint8_t *device_, uint8_t *state_)
      : device(device_), state(state_), fetch(reinterpret_cast<Word *>(state_ + kFetch)), constant_marks(reinterpret_cast<Mark *>(state_)),
        marks(reinterpret_cast<Mark *>(state_ + 0x10)) {}
  ~Record() {  // called from a function of the game's that knows the device: it goes on with what is set here
    if (rex::split::g_inside_device && rex::split::g_any_unpaid && state != device) rex::split::PayDevice();
  }
  Record(const Record &) = delete;
  uint8_t *At(uint32_t offset) const { return (rex::split::StateOffset(offset) ? state : device) + offset; }
  Word &W(uint32_t offset) { return *reinterpret_cast<Word *>(At(offset)); }
  uint8_t B(uint32_t offset) const { return *At(offset); }
  void SetB(uint32_t offset, uint32_t v) {
    uint8_t *const at = At(offset);
    if (*at != uint8_t(v)) Changed(at);
    *at = uint8_t(v);
  }
};

inline void Put(Word &w, uint32_t v, uint32_t shift, uint32_t bits) {
  const uint32_t m = ((1u << bits) - 1) << shift;
  w = (w & ~m) | (v << shift & m);
}

// One field of one word: the word, the field's shift and bits, the marks at + 0x10.
#define FNXF_XIII_2_FIELD_SETTERS(X) \
  X(82849BD0, 0x2948, 3, 8, 0x40) X(82849C00, 0x293C, 3, 1, 0x40200) X(8284A308, 0x2934, 2, 1, 0x800) X(8284A338, 0x2934, 4, 3, 0x20800) \
  X(8284A3B0, 0x2934, 7, 1, 0x20800) X(8284A3E8, 0x2934, 8, 3, 0x800) X(8284A418, 0x2934, 11, 3, 0x20800) X(8284A450, 0x2934, 17, 3, 0x20800) \
  X(8284A488, 0x2934, 14, 3, 0x800) X(8284A4B8, 0x2934, 20, 3, 0x800) X(8284A4E8, 0x2934, 23, 3, 0x20800) X(8284A520, 0x2934, 29, 3, 0x20800) \
  X(8284A558, 0x2934, 26, 3, 0x800) X(8284B160, 0x2948, 21, 1, 0x40) X(8284B2C8, 0x2FFC, 20, 3, 0x20000) X(8284B360, 0x2940, 3, 1, 0x100) \
  X(8284B390, 0x2940, 2, 1, 0x100) X(8284B3C0, 0x2940, 5, 1, 0x100) X(8284B420, 0x2FFC, 23, 7, 0) X(8284A588, 0x2900, 0, 8, 0x10000000) \
  X(8284A5A8, 0x2900, 8, 8, 0x10000000) X(8284A5C8, 0x2900, 16, 8, 0x10000000) X(8284A5E8, 0x28FC, 0, 8, 0x20000000) \
  X(8284A608, 0x28FC, 8, 8, 0x20000000) X(8284A628, 0x28FC, 16, 8, 0x20000000) X(8284B3F0, 0x2940, 8, 8, 0x100) \
  X(82849BA0, 0x2948, 0, 3, 0x40) X(8284A0C0, 0x293C, 0, 3, 0x200)
#define X(name, offset, shift, bits, marks10) \
  inline void Set_##name(Record &r, uint32_t v) { Put(r.W(offset), v, shift, bits); r.marks[0] |= marks10; }
FNXF_XIII_2_FIELD_SETTERS(X)
#undef X

inline void Set_8284A1F0(Record &r, uint32_t v) { Put(r.W(0x29B8), v, 10, 1); r.marks[2] |= 1ull << 37; }
inline void Set_8284B190(Record &r, uint32_t v) { r.W(0x28D8) = v; r.marks[0] |= 1ull << 38; }
inline void Set_82849298(Record &r, uint32_t v) { r.W(0x2FD0) = v; r.marks[0] |= 0x80000; }  // the vertex declaration
// The depth test and the stencil test: kept, and on only with a depth surface (0x3220).
inline void Set_8284A2C8(Record &r, uint32_t v) { r.W(0x3014) = v; Put(r.W(0x2934), r.W(0x3220) ? v : 0, 1, 1); r.marks[0] |= 0x20800; }
inline void Set_8284A370(Record &r, uint32_t v) { r.W(0x3018) = v; Put(r.W(0x2934), r.W(0x3220) ? v : 0, 0, 1); r.marks[0] |= 0x20800; }
// The colour mask: only with a colour surface (0x3210).
inline void Set_8284A868(Record &r, uint32_t v) { r.W(0x3004) = v; Put(r.W(0x28DC), r.W(0x3210) ? v : 0, 0, 4); r.marks[0] |= 1ull << 37; }
inline void Set_8284A060(Record &r, uint32_t v) { r.W(0x2904) = std::bit_cast<uint32_t>(float(double(v)) * (1.0f / 255.0f)); r.marks[0] |= 0x8000000; }  // alpha ref
inline void Set_8284ADD0(Record &r, uint32_t v) { r.W(0x294C) = v ? 1087 : 1024; Put(r.W(0x2944), v == 0, 16, 1); r.marks[0] |= 0xA0; }
// The depth bias: on for a face where either value of it is not 0.
inline void Set_8284A770(Record &r, uint32_t v) {
  const auto on = [&](uint32_t other) { return uint32_t(std::bit_cast<float>(uint32_t(r.W(other))) != 0.0f || std::bit_cast<float>(v) != 0.0f); };
  Put(r.W(0x2948), on(0x2A50), 11, 1);
  Put(r.W(0x2948), on(0x2A58), 12, 1);
  r.W(0x2A54) = v, r.W(0x2A5C) = v;
  r.marks[2] |= 1ull << 44 | 1ull << 42;
  r.marks[0] |= 0x40;
}
// its other value (2026-12-30), the slope's, in sixteenths.
inline void Set_8284A6A8(Record &r, uint32_t v) {
  const float bias = std::bit_cast<float>(v) * 16.0f;
  const auto on = [&](uint32_t other) { return uint32_t(bias != 0.0f || std::bit_cast<float>(uint32_t(r.W(other))) != 0.0f); };
  Put(r.W(0x2948), on(0x2A54), 11, 1);
  Put(r.W(0x2948), on(0x2A5C), 12, 1);
  r.W(0x2A50) = std::bit_cast<uint32_t>(bias), r.W(0x2A58) = std::bit_cast<uint32_t>(bias);
  r.marks[2] |= 1ull << 45 | 1ull << 43;
  r.marks[0] |= 0x40;
}
inline void Set_8284B2F8(Record &r, uint32_t v) {
  Put(r.W(0x2FFC), v, 17, 3);
  if (!(r.B(0x2B3F) & 0x20) && (r.W(0x2FFC) & 0xE0000) == 0x40000) r.marks[3] &= ~uint64_t(256);
  else r.marks[3] |= 256;
  r.marks[0] |= 0x100;
}
// High precision blending: four of the first target's formats have another one for it.
inline void Set_8284AE20(Record &r, uint32_t v) {
  r.W(0x3078) = v;
  if (!r.W(0x3210)) return;
  const uint32_t c = r.W(0x2884), f = c >> 16 & 15;
  if ((f != 2 && f != 3 && f != 10 && f != 12) || !((c >> 19 & 1) ^ v)) return;
  const uint32_t x = (((f + 3) << 17) & (~(v - 1) << 16)) | (((f >> 1) - 3) & (v - 1)) << 16;
  r.W(0x2884) = (c & ~0xF0000u) | (x & 0xF0000u);
  r.marks[0] |= 1ull << 56;
}

// Blending: 0x2FF8 the factors as set (colour in the low half, alpha in the high one), 0x2FFC bit 31 on, bit 30 the alpha apart.
inline uint32_t BlendOfColour(uint32_t s) { return (s & 0xFFFF) | (std::rotl((s & 0x1010) | (std::rotl(s, 4) & 0xFFFF0), 12) & 0xFFFF0000u & ~0x10100000u); }
inline void BlendWrite(Record &r) {
  const uint32_t s = r.W(0x2FF8), m = r.W(0x2FFC);
  const uint32_t x = !(m >> 31) ? 0x00010001u : m >> 30 & 1 ? s : BlendOfColour(s);
  for (uint32_t o : {0x2938, 0x2958, 0x295C, 0x2960}) r.W(o) = x;
  r.marks[0] |= 0x407;
}
// (an 'on' that is neither 0 nor 1 counts by its lowest bit in the mode and as a whole for the word, as in the game's code)
inline void BlendMode(Record &r, uint32_t bit, uint32_t v) {
  Put(r.W(0x2FFC), v, bit, 1);
  const uint32_t s = r.W(0x2FF8), m = r.W(0x2FFC);
  const bool on = bit == 31 ? v != 0 : m >> 31, apart = bit == 30 ? v != 0 : m >> 30 & 1;
  for (uint32_t o : {0x2938, 0x2958, 0x295C, 0x2960}) r.W(o) = !on ? 0x00010001u : apart ? s : BlendOfColour(s);
  r.marks[0] |= 0x407;
}
inline void BlendPart(Record &r, uint32_t v, uint32_t shift, uint32_t bits, bool alpha) {
  Put(r.W(0x2FF8), v, shift, bits);
  if (r.W(0x2FFC) >> 31 && (!alpha || r.W(0x2FFC) >> 30 & 1)) BlendWrite(r);
}
inline void Set_82849C38(Record &r, uint32_t v) { BlendMode(r, 31, v); }
inline void Set_82849FC8(Record &r, uint32_t v) { BlendMode(r, 30, v); }
inline void Set_82849CC8(Record &r, uint32_t v) { BlendPart(r, v, 5, 3, false); }
inline void Set_82849D58(Record &r, uint32_t v) { BlendPart(r, v, 0, 5, false); }
inline void Set_82849DE8(Record &r, uint32_t v) { BlendPart(r, v, 8, 5, false); }
inline void Set_82849E78(Record &r, uint32_t v) { BlendPart(r, v, 21, 3, true); }
inline void Set_82849EE8(Record &r, uint32_t v) { BlendPart(r, v, 16, 5, true); }
inline void Set_82849F58(Record &r, uint32_t v) { BlendPart(r, v, 24, 5, true); }

// Sampler states (slot, value): the fetch constant's words 3 and 4. 0x2A70 + slot the anisotropy asked for, 0x2A8A + slot how the filter
// between a volume's layers is made: bits 0 and 1 its own ones, bit 2 whether they count. 'aniso' the game's table.
inline void LayerFilter(Record &r, uint32_t slot, uint32_t mode) {
  Word *f = r.fetch + slot * 6;
  const uint32_t k = (mode >> 2) - 1, x = (std::rotr(uint32_t(f[3]), 1) & ~0x80080000u) | (f[3] & 0x80080000u);
  f[4] = (f[4] & ~3u) | (((mode & ~k) + (std::rotl(x, 13) & 0xFFF & k)) & 3u);
}
inline void MarkSlot(Record &r, uint32_t slot) { r.marks[1] |= (1ull << 63) >> (slot + 32); }
inline void LayerMode(Record &r, uint32_t slot, uint32_t mode) { LayerFilter(r, slot, mode); r.SetB(0x2A8A + slot, mode); MarkSlot(r, slot); }
inline void Set_8284B6E8(Record &r, uint32_t slot, uint32_t v) { LayerMode(r, slot, (r.B(0x2A8A + slot) & ~1u) | v); }
inline void Set_8284B540(Record &r, uint32_t slot, uint32_t v) { LayerMode(r, slot, (r.B(0x2A8A + slot) & ~2u) | v << 1); }
inline void Set_8284B7E0(Record &r, uint32_t slot, uint32_t v) { LayerMode(r, slot, (r.B(0x2A8A + slot) & ~4u) | v << 2); }
inline void FilterOf(Record &r, uint32_t slot, uint32_t v, const uint32_t *aniso, bool mag) {
  Word *f = r.fetch + slot * 6;
  const uint32_t other = f[4] >> (mag ? 11 : 10) & 1, a = v >> 2;
  Put(f[4], a, mag ? 10 : 11, 1);
  const uint32_t x = (aniso[r.B(0x2A70 + slot)] & ~((other | a) - 1)) << (mag ? 6 : 4) | a | v;
  Put(f[3], x, mag ? 19 : 21, 2);
  f[3] = (f[3] & ~0x0E000000u) | (std::rotl(x, mag ? 19 : 21) & 0x0E000000u);
  LayerFilter(r, slot, r.B(0x2A8A + slot));
  MarkSlot(r, slot);
}
inline void Set_8284B440(Record &r, uint32_t slot, uint32_t v, const uint32_t *aniso) { FilterOf(r, slot, v, aniso, false); }
inline void Set_8284B5E8(Record &r, uint32_t slot, uint32_t v, const uint32_t *aniso) { FilterOf(r, slot, v, aniso, true); }
inline void Set_8284B888(Record &r, uint32_t slot, uint32_t v, const uint32_t *aniso) {
  Word *f = r.fetch + slot * 6;
  if (f[4] & 0xC00) {
    Put(f[3], aniso[v], 25, 3);
    MarkSlot(r, slot);
  }
  r.SetB(0x2A70 + slot, v);
}

// Resources. 'M': the game's memory (uint32_t Read(va), void Write(va, v)). A resource taken off the device gets the number of the fence to come at + 8 (the game's Lock waits by it). Only while the
// device has such a number (0x2B1C): without one (a command buffer being made) the caller has to leave the call to the game's function.
inline bool CanBind(Record &r) { return r.W(0x2B1C) != 0; }
template <typename M> inline void Bind(Record &r, M &m, uint32_t offset, uint32_t va) {
  Word &slot = r.W(offset);
  if (slot) m.Write(slot + 8, r.W(0x2B1C));
  slot = va;
}
// A guest address as the GPU's: the 0xE0000000 view lies 4 KB further.
inline uint32_t GpuAddress(uint32_t a) { return (((a >> 20) + 512) & 0x1000) + (a & 0x1FFFFFFF); }

template <typename M> inline void Set_8284F548(Record &r, M &m, uint32_t slot, uint32_t va, uint64_t mark) {  // a texture
  Word *f = r.fetch + slot * 6;
  if (va) {
    uint32_t t[6];
    for (uint32_t i = 0; i < 6; i++) t[i] = m.Read(va + 28 + i * 4);
    const auto keep = [](Word &w, uint32_t v, uint32_t mask) { w = (v & ~mask) | (w & mask); };  // 'mask': the sampler's own bits
    keep(f[0], t[0], 0x003FFC00);
    keep(f[1], GpuAddress(t[1]), 0x800);
    f[2] = t[2];
    keep(f[3], t[3], 0x7FF80000);
    const uint32_t least = t[4] >> 2 & 15, most = t[4] >> 6 & 15, a = r.B(0x3044 + slot), b = r.B(0x305E + slot);
    f[4] = (f[4] & ~0x3FCu) | (least > a ? least : a) << 2 & 0x3C | (most < b ? most : b) << 6 & 0x3C0;
    keep(f[5], (((t[5] >> 20) + 512) & 0x1000) + (t[5] & 0x1FFFFE00), 0x1FF);
    r.marks[1] |= mark;
  } else {
    f[0] &= ~3u;
  }
  Bind(r, m, 0x3278 + slot * 4, va);
}
template <typename M> inline void Set_8284BF60(Record &r, M &m, uint32_t stream, uint32_t va, uint32_t offset, uint32_t stride, uint64_t mark) {
  if (va) {
    Word *f = r.fetch + (0x778 - stream * 8 - Record::kFetch) / 4;
    f[0] = GpuAddress(m.Read(va + 24) + offset);
    f[1] = m.Read(va + 28) - offset;
    r.marks[1] |= mark;
  }
  Bind(r, m, 0x3224 + stream * 4, va);
  r.SetB(0x3268 + stream, stride >> 2);
  if (stride >> 2 && stride >> 2 != r.B(0x2FE8 + stream)) r.marks[0] |= 0x80000;
}
template <typename M> inline void Set_8284C080(Record &r, M &m, uint32_t va) {
  Bind(r, m, 0x320C, va);
}  // the index buffer

// A shader's own constants: words for the device from + 0x480 on; then single words by a mask and a value.
template <typename M> inline void ShaderConstants(Record &r, M &m, uint32_t p, Mark &marks) {
  const uint64_t own = uint64_t(m.Read(p)) << 32 | m.Read(p + 4);
  marks &= ~own;
  g_unsent[&marks != r.constant_marks] |= own;
  if (m.Read(p + 8) | m.Read(p + 12)) r.marks[2] |= 1ull << 56;
  uint32_t a = p + 20;
  const uint32_t end = a + m.Read(p + 16);
  while (a < end) {  // (a list this code does not need)
    const uint32_t n = m.Read(a) & 0xFFFF;
    a += 4;
    if (!n) break;
    a += 4;
  }
  while (a < end) {
    const uint32_t h = m.Read(a), n = h & 0xFFFF;
    a += 4;
    if (!n) break;
    for (uint32_t i = 0; i < n; i++, a += 4) r.W(0x480 + (h >> 16) + i * 4) = m.Read(a);
  }
  while (a < end) {
    const uint32_t h = m.Read(a), n = h & 0xFFFF;
    a += 4;
    if (!n) return;
    for (uint32_t i = 0; i < n / 2; i++, a += 8) {  // (the count is the list's words, two a constant)
      const uint32_t o = 0x480 + (h >> 16) + i * 4;
      r.W(o) = (r.W(o) & m.Read(a)) | m.Read(a + 4);
    }
  }
}
template <typename M> inline void Set_82848E78(Record &r, M &m, uint32_t va) {  // the pixel shader
  Bind(r, m, 0x330C, va);
  r.marks[0] |= 0x120000;
  if (va)
    if (const uint32_t c = m.Read(va + 60)) ShaderConstants(r, m, va + 40 + c, r.constant_marks[1]);
}
template <typename M> inline void Set_82849080(Record &r, M &m, uint32_t va) {  // the vertex shader
  if (va) r.marks[0] |= 0x80000;
  Bind(r, m, 0x3310, va);
  r.SetB(0x2B3E, r.B(0x2B3E) & 0x7F);
  if (va)
    if (const uint32_t c = m.Read(va + 892)) ShaderConstants(r, m, va + 872 + c, r.constant_marks[0]);
}

// Targets, viewport and scissor. The game's functions also write packets into the console's command ring : nothing reads them here.
inline float F(uint32_t bits) { return std::bit_cast<float>(bits); }
inline uint32_t U(float v) { return std::bit_cast<uint32_t>(v); }
inline int32_t Whole(float v) {  // fctiwz
  if (v != v) return INT32_MIN;
  return v >= 2147483648.0f ? INT32_MAX : v <= -2147483648.0f ? INT32_MIN : int32_t(v);
}
// Whether the bound targets are the ones of a tiled scene (its settings at 0x2B3C, 0x3330, 0x34EC on).
inline bool Tiled(Record &r) {
  const uint32_t f = r.B(0x2B3C);
  if (f & 0x10) return true;
  if (!(f & 0x20)) return false;
  for (uint32_t i = 0; i < 20; i += 4)
    if (r.W(0x3210 + i) != r.W(0x3330 + i) && r.W(0x3210 + i)) return false;
  return true;
}
struct Rect { int32_t left, top, right, bottom; };
inline constexpr Rect kNoScissor = {0, 0, 65535, 65535};
inline void Set_8284BE68(Record &r, const Rect &c) {  // the scissor
  int32_t x = Whole(F(r.W(0x32E0))), y = Whole(F(r.W(0x32E4)));
  int32_t x2 = int32_t(uint32_t(Whole(F(r.W(0x32E8)))) + uint32_t(x)), y2 = int32_t(uint32_t(Whole(F(r.W(0x32EC)))) + uint32_t(y));
  r.W(0x32FC) = uint32_t(c.left), r.W(0x3300) = uint32_t(c.top), r.W(0x3304) = uint32_t(c.right), r.W(0x3308) = uint32_t(c.bottom);
  if (r.W(0x3000)) {
    if (x <= c.left) x = c.left;
    if (y <= c.top) y = c.top;
    if (x2 >= c.right) x2 = c.right;
    if (y2 >= c.bottom) y2 = c.bottom;
  }
  Put(r.W(0x28C4), uint32_t(y), 16, 15), Put(r.W(0x28C4), uint32_t(x), 0, 15);
  Put(r.W(0x28C8), uint32_t(y2), 16, 15), Put(r.W(0x28C8), uint32_t(x2), 0, 15);
}
template <typename M> inline void Set_8284C430(Record &r, M &m, float x, float y, float w, float h, float near, float far) {  // the viewport
  const uint32_t surface = r.W(0x3210) ? r.W(0x3210) : r.W(0x3220);
  if (!surface) return;
  int32_t width, height;
  if (Tiled(r)) {
    width = int32_t(r.W(0x34F4)), height = int32_t(r.W(0x34F8));
  } else {
    const uint32_t size = m.Read(surface + 36);
    width = int32_t(size >> 18) + 1, height = int32_t(size >> 3 & 0x7FFF) + 1;
  }
  const uint32_t ix = uint32_t(Whole(x)), iy = uint32_t(Whole(y));
  int32_t right = int32_t(uint32_t(Whole(w)) + ix), bottom = int32_t(uint32_t(Whole(h)) + iy);
  if (right >= width) right = width;
  if (bottom >= height) bottom = height;
  int32_t cw = int32_t(uint32_t(right) - ix), ch = int32_t(uint32_t(bottom) - iy);
  if (cw < 0 || ch < 0) cw = ch = 0;
  const float fw = float(cw), fh = float(ch);
  r.W(0x32E0) = U(x), r.W(0x32E4) = U(y), r.W(0x32E8) = U(fw), r.W(0x32EC) = U(fh), r.W(0x32F0) = U(near), r.W(0x32F4) = U(far), r.W(0x32F8) = 0;
  Set_8284BE68(r, Rect{int32_t(r.W(0x32FC)), int32_t(r.W(0x3300)), int32_t(r.W(0x3304)), int32_t(r.W(0x3308))});
  const float hw = fw * 0.5f, hh = fh * 0.5f;
  r.W(0x2918) = U(far - near), r.W(0x291C) = U(near), r.W(0x2908) = U(hw), r.W(0x290C) = U(hw + x), r.W(0x2910) = U(-hh), r.W(0x2914) = U(hh + y);
  r.marks[0] |= 0x7E00000;
}
template <typename M> inline void Set_8284C698(Record &r, M &m, const uint32_t v[6]) {  // D3DDevice_SetViewport: four whole numbers, two floats
  Set_8284C430(r, m, float(v[0]), float(v[1]), float(v[2]), float(v[3]), F(v[4]), F(v[5]));
}
template <typename M> inline void Set_8284C738(Record &r, M &m, uint32_t surface) {  // the samples and the pitch; viewport and scissor anew
  const uint32_t v = m.Read(surface + 24), samples = v >> 16 & 3;
  r.W(0x29BC) = !samples ? 0 : samples == 1 ? 0x8001 : 0xC003;
  r.W(0x2880) = v;
  r.marks[0] |= 1ull << 57;
  r.marks[2] |= 1ull << 36;
  r.W(0x32FC) = 0, r.W(0x3300) = 0, r.W(0x3304) = 65535, r.W(0x3308) = 65535;
  static constexpr uint32_t kWhole[6] = {0, 0, 65535, 65535, 0, 0x3F800000};
  Set_8284C698(r, m, kWhole);
}
// The bit of 0x2B3C that says the tiled scene's targets are bound and nothing speaks against drawing them so.
inline void TiledNote(Record &r) {
  const uint32_t f = r.B(0x2B3C);
  r.SetB(0x2B3C, (f & ~1u) | (!r.W(0x3324) && !(f & 12) && !r.B(0x3113) && Tiled(r)));
}
template <typename M> inline void Set_8284C7C8(Record &r, M &m, uint32_t i, uint32_t surface) {  // a colour target
  r.W(0x3210 + i * 4) = surface;
  if (surface) {
    const uint32_t k = i ? i + 1 : 0;
    Word &info = r.W(0x2884 + k * 4);
    info = m.Read(surface + 28);
    const uint32_t v = r.W(0x3078 + i * 4), f = info >> 16 & 15;
    if ((f == 2 || f == 3 || f == 10 || f == 12) && (info >> 19 & 1) ^ v) {  // (as Set_8284AE20)
      const uint32_t x = (((f + 3) << 17) & (~(v - 1) << 16)) | (((f >> 1) - 3) & (v - 1)) << 16;
      info = (info & ~0xF0000u) | (x & 0xF0000u);
    }
    r.marks[0] |= 1ull << (56 - k);
  }
  const auto whole = [](uint32_t f) { return f == 5 || f == 7 || f == 15; };
  if (i == 0) {
    if (!surface && whole(r.W(0x2884) >> 16 & 15)) {
      r.W(0x2884) &= ~0xF0000u;
      r.marks[0] |= 1ull << 56;
    }
    r.SetB(0x2B3F, r.B(0x2B3F) & 0xF7);
    if (surface && whole(m.Read(surface + 28) >> 16 & 15)) {
      r.SetB(0x2B3F, r.B(0x2B3F) | 8);
      r.marks[0] |= 0x100000;
    }
    if (const uint32_t s = surface ? surface : r.W(0x3220)) Set_8284C738(r, m, s);
    TiledNote(r);
  }
  if (i > 3) return;
  Put(r.W(0x28DC), r.W(0x3210 + i * 4) ? r.W(0x3004 + i * 4) : 0, i * 4, 4);
  r.marks[0] |= 1ull << 37;
}
template <typename M> inline void Set_8284CB58(Record &r, M &m, uint32_t surface) {  // the depth surface
  r.W(0x3220) = surface;
  if (surface) {
    if (!r.W(0x3210)) Set_8284C738(r, m, surface);
    r.W(0x2888) = m.Read(surface + 28);
    const uint32_t v = m.Read(surface + 32);
    r.W(0x2940) = v;
    r.SetB(0x2B3E, (r.B(0x2B3E) & ~0x20u) | (v & 1) << 5);
    if (r.B(0x2B3F) & 0x20 && Tiled(r)) Put(r.W(0x2880), r.W(0x34EC), 18, 14);
    r.marks[0] |= 1ull << 55 | 0x20100;
  } else {
    r.W(0x2940) &= ~15u;
    r.SetB(0x2B3E, r.B(0x2B3E) & 0xDF);
    r.marks[0] |= 0x100;
  }
  TiledNote(r);
  Put(r.W(0x2934), surface ? r.W(0x3014) : 0, 1, 1);
  Put(r.W(0x2934), surface ? r.W(0x3018) : 0, 0, 1);
  r.marks[0] |= 0x20800;
}

// The colour masks of targets 1 to 3.
inline void ColourMask(Record &r, uint32_t i, uint32_t v) {
  r.W(0x3004 + i * 4) = v;
  Put(r.W(0x28DC), r.W(0x3210 + i * 4) ? v : 0, i * 4, 4);
  r.marks[0] |= 1ull << 37;
}
inline void Set_8284A8A8(Record &r, uint32_t v) { ColourMask(r, 1, v); }
inline void Set_8284A8E8(Record &r, uint32_t v) { ColourMask(r, 2, v); }
inline void Set_8284A928(Record &r, uint32_t v) { ColourMask(r, 3, v); }
// The vertex shader's bool constants, from 'first' on.
template <typename M> inline void Set_82848CE0(Record &r, M &m, uint32_t first, uint32_t from, uint32_t count) {
  do {  // (as the game's code: at least one)
    Put(r.W(0x2790 + (first >> 5) * 4), m.Read(from) & 1, first & 31, 1);
    first++, from += 4;
  } while (--count);
  r.marks[2] |= 1ull << 56;
}
// The pixel shader's.
template <typename M> inline void Set_82848C80(Record &r, M &m, uint32_t first, uint32_t from, uint32_t count) {
  do {
    Put(r.W(0x2780 + (first >> 5) * 4), m.Read(from) & 1, first & 31, 1);
    first++, from += 4;
  } while (--count);
  r.marks[2] |= 1ull << 56;
}
// The first and the last level of a texture's mips: not past what the texture has.
// A sampler's level of detail bias (2026-12-30): in 32nds.
inline void Set_8284B9A8(Record &r, uint32_t slot, uint32_t v) {
  const double steps = double(std::bit_cast<float>(v) * 32.0f);
  const int64_t whole = steps != steps ? 0 : steps >= 2147483647.0 ? 2147483647 : steps <= -2147483648.0 ? -2147483648ll : int64_t(steps);
  Put(r.fetch[slot * 6 + 4], uint32_t(whole), 12, 10);
  r.marks[1] |= slot < 32 ? (1ull << 31) >> slot : 0;
}
template <typename M> inline void Set_8284BA48(Record &r, M &m, uint32_t slot, uint32_t v) {
  if (const uint32_t texture = r.W(0x3278 + slot * 4)) {
    const uint32_t least = m.Read(texture + 44) >> 2 & 15;
    Put(r.fetch[slot * 6 + 4], least > v ? least : v, 2, 4);
    MarkSlot(r, slot);
  }
  r.SetB(0x3044 + slot, v);
}
template <typename M> inline void Set_8284BAC8(Record &r, M &m, uint32_t slot, uint32_t v) {
  if (const uint32_t texture = r.W(0x3278 + slot * 4)) {
    const uint32_t most = m.Read(texture + 44) >> 6 & 15;
    Put(r.fetch[slot * 6 + 4], most < v ? most : v, 6, 4);
    MarkSlot(r, slot);
  }
  r.SetB(0x305E + slot, v);
}
// All targets at once: 'from' the depth surface and four colour surfaces.
template <typename M> inline void Set_8284CE30(Record &r, M &m, uint32_t from, uint32_t flags) {
  uint32_t depth = m.Read(from), colour[4];
  for (uint32_t i = 0; i < 4; i++) colour[i] = m.Read(from + 4 + i * 4);
  if (flags & 1 && r.B(0x2B3C) & 0x20) {  // the tiled scene's
    for (uint32_t i = 0; i < 4; i++) r.W(0x3330 + i * 4) = colour[i];
    r.W(0x3340) = depth;
    r.W(0x332C) = colour[0] ? colour[0] : depth;
  }
  for (uint32_t i = 0; i < 4; i++) {
    r.W(0x3210 + i * 4) = colour[i];
    const uint32_t k = i ? i + 1 : 0;
    if (colour[i]) {
      Word &info = r.W(0x2884 + k * 4);
      info = m.Read(colour[i] + 28);
      const uint32_t v = r.W(0x3078 + i * 4), f = info >> 16 & 15;
      if ((f == 2 || f == 3 || f == 10 || f == 12) && (info >> 19 & 1) ^ v) {
        const uint32_t x = (((f + 3) << 17) & (~(v - 1) << 16)) | (((f >> 1) - 3) & (v - 1)) << 16;
        info = (info & ~0xF0000u) | (x & 0xF0000u);
      }
    }
    Put(r.W(0x28DC), colour[i] ? r.W(0x3004 + i * 4) : 0, i * 4, 4);
    r.marks[0] |= 1ull << (56 - k) | 1ull << 37;
  }
  r.W(0x3220) = depth;
  if (depth) {
    const uint32_t v = m.Read(depth + 32);
    r.W(0x2888) = m.Read(depth + 28);
    r.W(0x2940) = v;
    r.SetB(0x2B3E, (r.B(0x2B3E) & ~0x20u) | (v & 1) << 5);
    r.marks[0] |= 1ull << 55 | 0x20100;
  } else {
    r.W(0x2940) &= ~15u;
    r.SetB(0x2B3E, r.B(0x2B3E) & 0xDF);
    r.marks[0] |= 0x100;
  }
  Put(r.W(0x2934), depth ? r.W(0x3014) : 0, 1, 1);
  Put(r.W(0x2934), depth ? r.W(0x3018) : 0, 0, 1);
  r.marks[0] |= 0x20800;
  const auto whole = [](uint32_t f) { return f == 5 || f == 7 || f == 15; };
  if (!colour[0] && whole(r.W(0x2884) >> 16 & 15)) r.W(0x2884) &= ~0xF0000u;
  const bool high = colour[0] && whole(m.Read(colour[0] + 28) >> 16 & 15);
  r.SetB(0x2B3F, (r.B(0x2B3F) & 0xF7) | (high ? 8 : 0));
  if (high) r.marks[0] |= 0x100000;
  if (const uint32_t s = colour[0] ? colour[0] : depth) Set_8284C738(r, m, s);
  TiledNote(r);
}

}  // namespace fnxf_xiii_2::native_device
