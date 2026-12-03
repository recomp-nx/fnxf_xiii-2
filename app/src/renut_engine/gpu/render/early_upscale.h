// fnxf_xiii_2 (2026-11-10): the scene's resolves upscaled before the post-processing without FSR 3.1 (early_upscale.cpp).
#pragma once

#include <cstdint>

namespace renut::gpu {

struct HostTexture;

// Draws src's picture (its top-left src_w x src_h texels) into dst's top-left dst_w x dst_h with Lanczos-2, or FSR 1's
// EASU with 'easu' (the boot menu's Upscaler: FSR1; no RCAS), alpha kept,
// on the render thread's command list. True when recorded: the caller binds its targets, pipeline, layout and viewport
// again.
bool EarlyUpscaleLocked(HostTexture *src, uint32_t src_w, uint32_t src_h, HostTexture *dst, uint32_t dst_w,
                        uint32_t dst_h, bool easu);
// fnxf_xiii_2 (2026-11-20): the same draw, bilinear, from a sampled render target (its descriptor slot, its allocation and
// the picture's size), already in a shader-read layout.
bool ScaleTargetIntoLocked(uint32_t src_slot, uint32_t src_alloc_w, uint32_t src_alloc_h, uint32_t src_w,
                           uint32_t src_h, HostTexture *dst, uint32_t dst_w, uint32_t dst_h);

}  // namespace renut::gpu
