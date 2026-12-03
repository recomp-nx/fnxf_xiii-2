// fnxf_xiii_2 (2026-11-19, a diagnostic: fnxf_xiii_2_diag_tic_width_test): can a texture descriptor narrower than its
// block-linear image read that image correctly? For dynamic resolution without shader code: a 1120x630 descriptor
// over the 1280x720 target the scene drew its top-left 1120x630 into, so the game's 0..1 coordinates cover the drawn
// part and clamp-to-edge stops at its edge.
//
// A block-linear descriptor (deko3d source/maxwell/texture_image_control_block.h) has no pitch: the row length comes
// from the width. Its word 3 bits 10-12 (deko3d: sparse_tile_width_gobs_log2, set from DkImage::m_tileW, which only
// sparse images have) round the row length up to 2^k 64-byte GOB columns. First run (session 167): k = 4 honoured
// (1120 over 1280 RGBA8 read exactly), k = 7 not (the same as none).
//
// Part 1, the probe: for each k (0-7), image width and descriptor width, the texel (0, 128) is read through the
// descriptor: the first texel of the second row of tiles (tiles 16 GOBs = 128 rows tall here), whose address is the
// row length the hardware used. From the texel the image gives back, that length in GOB columns.
// Part 2, the levels: for 1280x720 and 1920x1080, RGBA8 and RGBA16F, and dynamic resolution's levels 50-90%, the image
// width (padded, if needed) and the k that make the level's width round up to the image's row, chosen from what the
// probe found honoured; each such combination checked in full (texelFetch at every texel, normalized coordinates at
// each texel centre, texture() past the right edge with clamp-to-edge).
// Runs once at start, before the renderer makes its device, on a device of its own. Each line to stderr
// (rex_stderr.log, written at once) and to the session log.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <deko3d.h>
#include <switch.h>
#include <fmt/format.h>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "uam_api.h"

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_diag_tic_width_test, false, "Game/Diagnostics",
                    "At start: whether a texture descriptor narrower than its tiled image reads it correctly (dynamic "
                    "resolution without shader code); the results in the log ([tic test])")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace fnxf_xiii_2 {

namespace {

// p.x, p.y: the descriptor's size; p.z: 1 for a float format (texels hold x and y as floats); p.w: 1 for the probe
// (only the texel (0, 128)).
constexpr const char *kShader = R"(#version 460
layout(local_size_x = 8, local_size_y = 8) in;
layout(binding = 0) uniform sampler2D tex;
layout(std430, binding = 0) buffer Out { uint o[]; };
layout(std140, binding = 0) uniform Params { uvec4 p; };
uint pack(vec4 v)
{
    if (p.z != 0u)
        return uint(v.x + 0.5) | (uint(v.y + 0.5) << 16);
    uvec4 u = uvec4(round(clamp(v, 0.0, 1.0) * 255.0));
    return u.x | (u.y << 8) | (u.z << 16) | (u.w << 24);
}
void main()
{
    uvec2 at = gl_GlobalInvocationID.xy;
    uint w = p.x, h = p.y;
    if (p.w != 0u) {
        if (at.x == 0u && at.y == 0u)
            o[0] = pack(texelFetch(tex, ivec2(0, 128), 0));
        return;
    }
    if (at.x >= w || at.y >= h)
        return;
    uint i = at.y * w + at.x;
    o[i] = pack(texelFetch(tex, ivec2(at), 0));
    o[w * h + i] = pack(textureLod(tex, (vec2(at) + 0.5) / vec2(w, h), 0.0));
    if (at.x == 0u)
        o[2u * w * h + at.y] = pack(textureLod(tex, vec2((float(w) + 3.5) / float(w), (float(at.y) + 0.5) / float(h)), 0.0));
}
)";

uint32_t Pattern(uint32_t x, uint32_t y) { return x | (y << 16); }
uint32_t AlignUp(uint32_t v, uint32_t a) { return (v + a - 1) & ~(a - 1); }

// Each line to stderr (rex_stderr.log, unbuffered on the card: the session log is lost when the process dies) and to
// the session log.
void Say(const std::string &line) {
  std::fprintf(stderr, "[tic test] %s\n", line.c_str());
  std::fflush(stderr);
  REXLOG_INFO("[tic test] {}", line);
}

// deko3d's errors logged, not its default (an error dialog and exit).
void DebugCallback(void *, const char *context, DkResult result, const char *message) {
  std::fprintf(stderr, "[tic test] deko3d %s (%d) in %s: %s\n", result == DkResult_Success ? "note" : "error",
               int(result), context ? context : "?", message ? message : "");
  std::fflush(stderr);
}

struct Format {
  const char *name;
  DkImageFormat dk;
  uint32_t bytes;
  bool is_float;
};
constexpr Format kRgba8 = {"RGBA8", DkImageFormat_RGBA8_Unorm, 4, false};
constexpr Format kRgba16f = {"RGBA16F", DkImageFormat_RGBA16_Float, 8, true};

struct Gpu {
  DkDevice dev = nullptr;
  DkQueue queue = nullptr;
  DkCmdBuf cmd = nullptr;
  DkMemBlock cmd_mem = nullptr, code = nullptr, misc = nullptr, out = nullptr;
  DkShader shader{};
  uint32_t out_size = 0;

  DkMemBlock Block(uint32_t size, uint32_t flags) {
    DkMemBlockMaker m;
    dkMemBlockMakerDefaults(&m, dev, AlignUp(size, DK_MEMBLOCK_ALIGNMENT));
    m.flags = flags;
    return dkMemBlockCreate(&m);
  }
  template <typename F>
  void Run(F &&record) {
    dkCmdBufClear(cmd);
    dkCmdBufAddMemory(cmd, cmd_mem, 0, 0x10000);
    record();
    dkQueueSubmitCommands(queue, dkCmdBufFinishList(cmd));
    dkQueueWaitIdle(queue);
  }
};

struct Image {
  DkMemBlock mem = nullptr;
  DkImageLayout layout{};
  DkImage image{};
  uint32_t w = 0, h = 0;
  const Format *fmt = nullptr;
  bool ok = false;
};

// An image as the renderer makes a render target (UsageRender: deko3d picks the tile height from the height), with
// the pattern: texel (x, y) = x | y << 16 (RGBA8: R, G the x, B, A the y; RGBA16F: R = x, G = y as halves).
Image MakeImage(Gpu &g, const Format &f, uint32_t w, uint32_t h) {
  Image im;
  im.w = w;
  im.h = h;
  im.fmt = &f;
  DkImageLayoutMaker lm;
  dkImageLayoutMakerDefaults(&lm, g.dev);
  lm.flags = DkImageFlags_UsageRender | DkImageFlags_Usage2DEngine;
  lm.format = f.dk;
  lm.dimensions[0] = w;
  lm.dimensions[1] = h;
  dkImageLayoutInitialize(&im.layout, &lm);
  im.mem = g.Block(uint32_t(dkImageLayoutGetSize(&im.layout)), DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image);
  if (!im.mem)
    return im;
  dkImageInitialize(&im.image, &im.layout, im.mem, 0);
  DkMemBlock staging = g.Block(w * h * f.bytes, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached);
  if (!staging)
    return im;
  if (f.is_float) {
    auto *px = static_cast<__fp16 *>(dkMemBlockGetCpuAddr(staging));
    for (uint32_t y = 0; y < h; y++)
      for (uint32_t x = 0; x < w; x++) {
        __fp16 *t = px + 4 * (size_t(y) * w + x);
        t[0] = __fp16(float(x));
        t[1] = __fp16(float(y));
        t[2] = __fp16(0.0f);
        t[3] = __fp16(1.0f);
      }
  } else {
    auto *px = static_cast<uint32_t *>(dkMemBlockGetCpuAddr(staging));
    for (uint32_t y = 0; y < h; y++)
      for (uint32_t x = 0; x < w; x++)
        px[size_t(y) * w + x] = Pattern(x, y);
  }
  DkImageView view;
  dkImageViewDefaults(&view, &im.image);
  DkCopyBuf src = {dkMemBlockGetGpuAddr(staging), 0, 0};
  DkImageRect rect = {0, 0, 0, w, h, 1};
  g.Run([&] { dkCmdBufCopyBufferToImage(g.cmd, &src, &view, &rect, 0); });
  dkMemBlockDestroy(staging);
  im.ok = true;
  return im;
}

void FreeImage(Image &im) {
  if (im.mem)
    dkMemBlockDestroy(im.mem);
  im = Image{};
}

// The image's descriptor with another size and width spacing (k < 0: as deko3d made it), dispatched; the results
// in g.out.
const volatile uint32_t *Read(Gpu &g, Image &im, uint32_t w, uint32_t h, int k, bool probe) {
  uint8_t *mcpu = static_cast<uint8_t *>(dkMemBlockGetCpuAddr(g.misc));
  const DkGpuAddr mgpu = dkMemBlockGetGpuAddr(g.misc);
  DkImageView view;
  dkImageViewDefaults(&view, &im.image);
  DkImageDescriptor d;
  dkImageDescriptorInitialize(&d, &view, false, false);
  uint32_t word[8];
  static_assert(sizeof(d) == sizeof(word), "a descriptor is 32 bytes");
  std::memcpy(word, &d, sizeof(word));
  word[4] = (word[4] & ~0xFFFFu) | ((w - 1) & 0xFFFFu);  // width_minus_one
  word[5] = (word[5] & ~0xFFFFu) | ((h - 1) & 0xFFFFu);  // height_minus_one
  if (k >= 0)
    word[3] = (word[3] & ~(7u << 10)) | (uint32_t(k) << 10);  // the width spacing
  std::memcpy(mcpu + 0, word, 32);
  DkSampler s;
  dkSamplerDefaults(&s);
  s.wrapMode[0] = s.wrapMode[1] = s.wrapMode[2] = DkWrapMode_ClampToEdge;
  DkSamplerDescriptor sd;
  dkSamplerDescriptorInitialize(&sd, &s);
  std::memcpy(mcpu + 32, &sd, 32);
  const uint32_t params[4] = {w, h, im.fmt->is_float ? 1u : 0u, probe ? 1u : 0u};
  std::memcpy(mcpu + 256, params, sizeof(params));
  const uint32_t clear = probe ? 4u : 3u * w * h * 4u;
  std::memset(dkMemBlockGetCpuAddr(g.out), 0xEE, clear);
  g.Run([&] {
    dkCmdBufBarrier(g.cmd, DkBarrier_Full, DkInvalidateFlags_Image | DkInvalidateFlags_Descriptors |
                                               DkInvalidateFlags_Shader | DkInvalidateFlags_L2Cache);
    const DkShader *shaders[] = {&g.shader};
    dkCmdBufBindShaders(g.cmd, DkStageFlag_Compute, shaders, 1);
    dkCmdBufBindImageDescriptorSet(g.cmd, mgpu + 0, 1);
    dkCmdBufBindSamplerDescriptorSet(g.cmd, mgpu + 32, 1);
    const DkResHandle tex = dkMakeTextureHandle(0, 0);
    dkCmdBufBindTextures(g.cmd, DkStage_Compute, 0, &tex, 1);
    const DkBufExtents ubo = {mgpu + 256, 256};
    dkCmdBufBindUniformBuffers(g.cmd, DkStage_Compute, 0, &ubo, 1);
    const DkBufExtents ssbo = {dkMemBlockGetGpuAddr(g.out), g.out_size};
    dkCmdBufBindStorageBuffers(g.cmd, DkStage_Compute, 0, &ssbo, 1);
    if (probe)
      dkCmdBufDispatchCompute(g.cmd, 1, 1, 1);
    else
      dkCmdBufDispatchCompute(g.cmd, (w + 7) / 8, (h + 7) / 8, 1);
    dkCmdBufBarrier(g.cmd, DkBarrier_Full, DkInvalidateFlags_L2Cache);
  });
  return static_cast<const volatile uint32_t *>(dkMemBlockGetCpuAddr(g.out));
}

// The row length (GOB columns) the hardware used for a descriptor of width w and spacing k over the image, from the
// texel at (0, 128) (needs the image 128+ rows of tiles 16 GOBs tall, h >= 256); -1 when the texel is not one of the
// pattern's.
int ProbeColumns(Gpu &g, Image &im, uint32_t w, int k) {
  const uint32_t got = Read(g, im, w, 256, k, true)[0];
  const uint32_t gx = got & 0xFFFF, gy = got >> 16;
  const uint32_t per_gob = 64 / im.fmt->bytes;
  const uint32_t img_cols = (im.w * im.fmt->bytes + 63) / 64;
  if (gx % per_gob)
    return -1;
  if (gy == 0)
    return int(gx / per_gob);
  if (gy == 128)
    return int(img_cols + gx / per_gob);
  return -1;
}

// The full check of a descriptor (w x h, spacing k) over the image: the count of wrong results, and a line.
uint32_t Check(Gpu &g, Image &im, uint32_t w, uint32_t h, int k, std::string &line) {
  const volatile uint32_t *res = Read(g, im, w, h, k, false);
  uint32_t bad[3] = {}, at[3][2] = {}, got[3] = {};
  const uint32_t n = w * h;
  auto note = [&](int part, uint32_t x, uint32_t y, uint32_t v, uint32_t want) {
    if (v == want)
      return;
    if (bad[part]++ == 0) {
      at[part][0] = x;
      at[part][1] = y;
      got[part] = v;
    }
  };
  for (uint32_t y = 0; y < h; y++) {
    for (uint32_t x = 0; x < w; x++) {
      note(0, x, y, res[size_t(y) * w + x], Pattern(x, y));
      note(1, x, y, res[n + size_t(y) * w + x], Pattern(x, y));
    }
    note(2, w - 1, y, res[2 * n + y], Pattern(w - 1, y));
  }
  static const char *const kPart[3] = {"texelFetch", "normalized", "clamp"};
  line.clear();
  for (int part = 0; part < 3; part++) {
    if (!bad[part])
      line += fmt::format("{} ok; ", kPart[part]);
    else
      line += fmt::format("{} {} wrong (first at {},{}: texel {},{}); ", kPart[part], bad[part], at[part][0],
                          at[part][1], got[part] & 0xFFFF, got[part] >> 16);
  }
  return bad[0] + bad[1] + bad[2];
}

}  // namespace

void TicWidthTest() {
  if (!REXCVAR_GET(fnxf_xiii_2_diag_tic_width_test))
    return;
  Say("start");
  uam::init(false);
  const uam::Result cs = uam::compile(uam::Stage::Compute, kShader);
  if (!cs.ok || cs.dksh.empty()) {
    Say("the compute shader did not compile: " + cs.log.substr(0, 400));
    return;
  }
  Gpu g;
  DkDeviceMaker dm;
  dkDeviceMakerDefaults(&dm);
  dm.cbDebug = DebugCallback;
  g.dev = dkDeviceCreate(&dm);
  if (!g.dev) {
    Say("no device");
    return;
  }
  g.out_size = 3 * 1920 * 1080 * 4;
  g.cmd_mem = g.Block(0x10000, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached);
  g.code = g.Block(uint32_t(cs.dksh.size()) + 0x1000,
                   DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached | DkMemBlockFlags_Code);
  g.misc = g.Block(0x1000, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached);
  g.out = g.Block(g.out_size, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuUncached);
  if (!g.cmd_mem || !g.code || !g.misc || !g.out) {
    Say("memory could not be had");
  } else {
    std::memcpy(dkMemBlockGetCpuAddr(g.code), cs.dksh.data(), cs.dksh.size());
    DkShaderMaker sm;
    dkShaderMakerDefaults(&sm, g.code, 0);
    dkShaderInitialize(&g.shader, &sm);
    DkQueueMaker qm;
    dkQueueMakerDefaults(&qm, g.dev);
    g.queue = dkQueueCreate(&qm);
    DkCmdBufMaker cbm;
    dkCmdBufMakerDefaults(&cbm, g.dev);
    g.cmd = dkCmdBufCreate(&cbm);

    // ---- Part 1: what each k does. RGBA8 images 4096, 2048, 1280 wide (256, 128, 80 GOB columns), 256 rows.
    bool honoured[8] = {};
    for (const uint32_t img_w : {4096u, 2048u, 1280u}) {
      Image im = MakeImage(g, kRgba8, img_w, 256);
      if (!im.ok) {
        Say(fmt::format("probe: the {}-wide image could not be made", img_w));
        FreeImage(im);
        continue;
      }
      const uint32_t img_cols = img_w / 16;
      for (int k = 0; k < 8; k++) {
        std::string line;
        bool matches_rounding = true;
        for (uint32_t w = 16; w <= img_w; w += (w < 256 ? 16 : w < 1024 ? 64 : 128)) {
          const uint32_t cols = (w + 15) / 16;
          const int hw = ProbeColumns(g, im, w, k);
          const int want = int(AlignUp(cols, 1u << k));
          if (hw != want)
            matches_rounding = false;
          if (w == img_w || w % 256 == 0 || hw != want)
            line += fmt::format("{}:{}{} ", w, hw, hw == want ? "" : "!");
        }
        if (matches_rounding)
          honoured[k] = true;
        Say(fmt::format("probe: image {} wide ({} columns), k {} ({} columns): {} (width:columns used; '!' not "
                        "align(width columns, {})): {}",
                        img_w, img_cols, k, 1 << k, matches_rounding ? "rounds as expected" : "does NOT", 1 << k,
                        line));
      }
      FreeImage(im);
    }
    std::string hk;
    for (int k = 0; k < 8; k++)
      hk += fmt::format("{}{} ", k, honoured[k] ? "" : "(no)");
    Say("probe: the spacings that round the row length everywhere: " + hk);

    // ---- Part 2: dynamic resolution's levels, each checked in full where some honoured k makes it work.
    struct Target {
      const Format *fmt;
      uint32_t w, h;
    };
    const Target targets[] = {{&kRgba8, 1280, 720}, {&kRgba16f, 1280, 720}, {&kRgba8, 1920, 1080},
                              {&kRgba16f, 1920, 1080}};
    for (const Target &t : targets) {
      const uint32_t per_gob = 64 / t.fmt->bytes;
      const uint32_t full_cols = (t.w + per_gob - 1) / per_gob;
      for (const uint32_t pct : {90u, 80u, 70u, 60u, 50u}) {
        const uint32_t lw = (t.w * pct + 50) / 100, lh = (t.h * pct + 50) / 100;
        const uint32_t level_cols = (lw + per_gob - 1) / per_gob;
        // The smallest honoured k whose rounding takes the level's width and the full width to the same row: the
        // image's width padded to that row.
        int k_use = -1;
        uint32_t row = 0;
        for (int k = 0; k < 8 && k_use < 0; k++) {
          if (!honoured[k])
            continue;
          const uint32_t a = AlignUp(level_cols, 1u << k), b = AlignUp(full_cols, 1u << k);
          if (a == b) {
            k_use = k;
            row = b;
          }
        }
        if (k_use < 0) {
          Say(fmt::format("level {}x{} {} {}% ({}x{}): no honoured spacing takes {} columns to the image's {}: "
                          "shader code needed",
                          t.w, t.h, t.fmt->name, pct, lw, lh, level_cols, full_cols));
          continue;
        }
        const uint32_t img_w = row * per_gob;
        Image im = MakeImage(g, *t.fmt, img_w, t.h);
        if (!im.ok) {
          Say(fmt::format("level {}x{} {} {}%: the {}-wide image could not be made", t.w, t.h, t.fmt->name, pct,
                          img_w));
          FreeImage(im);
          continue;
        }
        std::string line;
        const uint32_t bad = Check(g, im, lw, lh, k_use, line);
        Say(fmt::format("level {}x{} {} {}% ({}x{}): k {}, image {} wide ({}% of the width{}): {}{}", t.w, t.h,
                        t.fmt->name, pct, lw, lh, k_use, img_w, img_w * 100 / t.w,
                        img_w == t.w ? ", no padding" : ", padded", line, bad ? "FAIL" : "PASS"));
        // The full-size descriptor over the same (padded) image: the level 100% still reads right with that k.
        if (pct == 90) {
          const uint32_t bad_full = Check(g, im, t.w, t.h, k_use, line);
          Say(fmt::format("level {}x{} {} 100% over that image with k {}: {}{}", t.w, t.h, t.fmt->name, k_use, line,
                          bad_full ? "FAIL" : "PASS"));
        }
        FreeImage(im);
      }
    }
    dkCmdBufDestroy(g.cmd);
    dkQueueDestroy(g.queue);
  }
  for (DkMemBlock b : {g.cmd_mem, g.code, g.misc, g.out})
    if (b)
      dkMemBlockDestroy(b);
  dkDeviceDestroy(g.dev);
  Say("done");
}

}  // namespace fnxf_xiii_2
