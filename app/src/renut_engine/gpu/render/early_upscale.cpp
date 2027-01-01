// fnxf_xiii_2 (2026-11-10): a scene smaller than the output (1024x576 at 1280x720; 1024x576 / 1600x900 at 1920x1080)
// without FSR 3.1: its picture was finished at the scene's size, the UI drawn over it, and the whole frame scaled up at
// the scan-out (the UI soft). Now, as with FSR 3.1 before the post-processing (draw.cpp EarlyFsrBeforePostLocked), the
// scene's resolves are upscaled with Lanczos-2 into their output-size variants at the post-processing's first draw, and
// the post-processing and the UI draw at the output's size (their targets promoted). The scene's resolves are already
// single-sampled (MSAA's too), so the pass reads them, not the scene's target. Switch only (the GLSL host shaders).
#include "renut_engine/gpu/render/early_upscale.h"
#include <atomic>
#include <rex/once.h>  // fnxf_xiii_2 (2026-12-28, from mf2_nx)

#include <algorithm>
#include <memory>
#include <unordered_map>

#include <plume_render_interface.h>
#include <rex/cvar.h>

#include "renut_engine/gpu/backend/backend.h"
#include "renut_engine/gpu/backend/gpu_profile.h"
#include "renut_engine/gpu/backend/video.h"
#include "renut_engine/gpu/log.h"
#include "renut_engine/gpu/render/textures.h"

REXCVAR_DECLARE(bool, fnxf_xiii_2_fsr1_half);  // render/fsr1.cpp
REXCVAR_DEFINE_INT32(fnxf_xiii_2_early_upscale_filter, 0, "Game/Renut",
                     "Diagnostic (2026-11-10): the early upscale's filter (fnxf_xiii_2_early_upscale): 0 Lanczos-2, 1 bilinear, "
                     "2 nearest texel")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

#if defined(PLUME_DEKO3D)

#include "host_shaders/early_easu_ps.deko3d.h"
#include "host_shaders/early_easu_h_ps.deko3d.h"  // fnxf_xiii_2 (2026-12-31, fnxf_xiii_2_fsr1_half)
#include "host_shaders/early_upscale_ps.deko3d.h"
#include "host_shaders/fullscreen_vs.deko3d.h"

namespace renut::gpu {
namespace {

struct EarlyUpscale {
  bool failed = false;
  std::unique_ptr<plume::RenderShader> vs, ps, easu_ps;
  // by the target's format, | 0x80000000 for EASU
  std::unordered_map<uint32_t, std::unique_ptr<plume::RenderPipeline>> pipelines;
  std::unique_ptr<plume::RenderFramebuffer> framebuffer;                         // made each run
};
EarlyUpscale g_up;

plume::RenderPipeline *PipelineFor(VideoState &s, plume::RenderFormat format, bool easu) {
  EarlyUpscale &u = g_up;
  if (!u.vs) {
    u.vs = CreateHostShader(s.device.get(), RENUT_HOST_SHADER(fullscreen_vs), "fullscreen_vs");
    u.ps = CreateHostShader(s.device.get(), RENUT_HOST_SHADER(early_upscale_ps), "early_upscale_ps");
    u.easu_ps = REXCVAR_GET(fnxf_xiii_2_fsr1_half)  // fnxf_xiii_2 (2026-12-31): render/fsr1.cpp
                    ? CreateHostShader(s.device.get(), RENUT_HOST_SHADER(early_easu_h_ps), "early_easu_h_ps")
                    : CreateHostShader(s.device.get(), RENUT_HOST_SHADER(early_easu_ps), "early_easu_ps");
    if (!u.vs || !u.ps) {
      u.failed = true;
      RGPU_WARN("[upscale] the early upscale's shaders could not be made: the frame is scaled up at the scan-out");
      return nullptr;
    }
  }
  if (easu && !u.easu_ps)
    easu = false;  // Lanczos-2 then
  auto &pipeline = u.pipelines[uint32_t(format) | (easu ? 0x80000000u : 0u)];
  if (!pipeline) {
    plume::RenderGraphicsPipelineDesc desc;
    desc.pipelineLayout = s.utility_layout.get();
    desc.vertexShader = u.vs.get();
    desc.pixelShader = easu ? u.easu_ps.get() : u.ps.get();
    desc.primitiveTopology = plume::RenderPrimitiveTopology::TRIANGLE_LIST;
    desc.cullMode = plume::RenderCullMode::NONE;
    desc.renderTargetCount = 1;
    desc.renderTargetFormat[0] = format;
    desc.renderTargetBlend[0] = plume::RenderBlendDesc::Copy();
    desc.depthTargetFormat = plume::RenderFormat::UNKNOWN;
    pipeline = s.device->createGraphicsPipeline(desc);
    if (!pipeline) {
      RGPU_WARN("[upscale] the early upscale's pipeline (format {}) could not be made", uint32_t(format));
      return nullptr;
    }
    pipeline->setName("renut early upscale");
  }
  return pipeline.get();
}

}  // namespace

namespace {
bool ScaleLocked(uint32_t src_slot, uint32_t src_alloc_w, uint32_t src_alloc_h, uint32_t src_w, uint32_t src_h,
                 HostTexture *dst, uint32_t dst_w, uint32_t dst_h, bool easu, float filter, const char *what);
}

bool EarlyUpscaleLocked(HostTexture *src, uint32_t src_w, uint32_t src_h, HostTexture *dst, uint32_t dst_w,
                        uint32_t dst_h, bool easu) {
  if (!src || !dst || src == dst || !src->texture || src->slot == UINT32_MAX)
    return false;
  src_w = std::min(src_w, src->alloc_width);
  src_h = std::min(src_h, src->alloc_height);
  if (!dst || !State().command_list)
    return false;
  State().command_list->setFramebuffer(nullptr);  // as before: no target bound while the source changes layout
  TransitionTextureLocked(src, plume::RenderTextureLayout::SHADER_READ);
  static std::atomic<uint64_t> filter_once_{0};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const float filter = rex::OnceValue<float>(filter_once_, [&] { return float(REXCVAR_GET(fnxf_xiii_2_early_upscale_filter)); });
  return ScaleLocked(src->slot, src->alloc_width, src->alloc_height, src_w, src_h, dst, dst_w, dst_h, easu, filter,
                     "the scene's resolve upscaled before the post-processing");
}

// fnxf_xiii_2 (2026-11-20): a whole render target scaled into a texture (draw.cpp ScreenIntoSceneTextureLocked), bilinear.
bool ScaleTargetIntoLocked(uint32_t src_slot, uint32_t src_alloc_w, uint32_t src_alloc_h, uint32_t src_w,
                           uint32_t src_h, HostTexture *dst, uint32_t dst_w, uint32_t dst_h) {
  return ScaleLocked(src_slot, src_alloc_w, src_alloc_h, src_w, src_h, dst, dst_w, dst_h, false, 1.0f,
                     "a screen-size resolve scaled into its scene-size texture");
}

namespace {
bool ScaleLocked(uint32_t src_slot, uint32_t src_alloc_w, uint32_t src_alloc_h, uint32_t src_w, uint32_t src_h,
                 HostTexture *dst, uint32_t dst_w, uint32_t dst_h, bool easu, float filter, const char *what) {
  VideoState &s = State();
  EarlyUpscale &u = g_up;
  if (u.failed || !dst || !dst->texture || src_slot == UINT32_MAX || !src_alloc_w || !src_alloc_h || !src_w ||
      !src_h || !dst_w || !dst_h || !s.command_list)
    return false;
  src_w = std::min(src_w, src_alloc_w);
  src_h = std::min(src_h, src_alloc_h);
  dst_w = std::min(dst_w, dst->alloc_width);
  dst_h = std::min(dst_h, dst->alloc_height);
  plume::RenderPipeline *pipeline = PipelineFor(s, dst->host_format, easu);
  if (!pipeline)
    return false;
  if (u.framebuffer)
    Video::RetireLocked(std::move(u.framebuffer));
  const plume::RenderTexture *targets[1] = {dst->texture.get()};
  u.framebuffer = s.device->createFramebuffer(plume::RenderFramebufferDesc(targets, 1, nullptr));
  if (!u.framebuffer)
    return false;
  static const uint32_t kLabel = gpu_profile::Label("early upscale");
  plume::RenderCommandList *cmd = s.command_list;
  gpu_profile::Mark(s, kLabel);
  cmd->setFramebuffer(nullptr);
  TransitionTextureLocked(dst, plume::RenderTextureLayout::COLOR_WRITE);
  cmd->setGraphicsPipelineLayout(s.utility_layout.get());
  cmd->setGraphicsDescriptorSet(s.texture_set.get(), 0);
  cmd->setGraphicsDescriptorSet(s.sampler_set.get(), 1);
  UtilityPush push{};
  // scale: the picture's last texel centre in texture coordinates (the fetches' clamp); translate: its size in texels.
  push.scale[0] = (float(src_w) - 0.5f) / float(src_alloc_w);
  push.scale[1] = (float(src_h) - 0.5f) / float(src_alloc_h);
  push.translate[0] = float(src_w);
  push.translate[1] = float(src_h);
  push.texture_index = src_slot;
  push.sampler_index = kLinearClampSamplerSlot;
  push.param0 = filter;
  cmd->setFramebuffer(u.framebuffer.get());
  cmd->setViewports(plume::RenderViewport(0.0f, 0.0f, float(dst_w), float(dst_h)));
  cmd->setScissors(plume::RenderRect(0, 0, int32_t(dst_w), int32_t(dst_h)));
  cmd->setPipeline(pipeline);
  cmd->setGraphicsPushConstants(0, &push, 0, sizeof(push));
  cmd->drawInstanced(3, 1, 0, 0);
  cmd->setFramebuffer(nullptr);
  TransitionTextureLocked(dst, plume::RenderTextureLayout::SHADER_READ);
  static uint32_t logged = 0;
  if (logged++ < 8)
    RGPU_INFO("[upscale] {} ({}): {}x{} -> {}x{}", what,
              easu ? "FSR 1 EASU" : filter > 0.5f ? "bilinear" : "Lanczos-2", src_w, src_h, dst_w, dst_h);
  return true;
}
}  // namespace

}  // namespace renut::gpu

#else  // !PLUME_DEKO3D

namespace renut::gpu {
bool EarlyUpscaleLocked(HostTexture *, uint32_t, uint32_t, HostTexture *, uint32_t, uint32_t, bool) { return false; }
bool ScaleTargetIntoLocked(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, HostTexture *, uint32_t, uint32_t) {
  return false;
}
}  // namespace renut::gpu

#endif
