/**
 * @file    gpu/log.h
 * @brief   Log category for the native renderer.
 */
#pragma once

#include <rex/cvar.h>
#include <rex/logging.h>

REXCVAR_DECLARE(bool, log_diagnostics);  // sdk/src/system/xobject.cpp

namespace renut::gpu::log {
inline const rex::LogCategoryId Gpu = rex::RegisterLogCategory("renut_gpu");
}

// fnxf_xiii_2 (2026-12-04): the renderer's lines in the log only with log_diagnostics; errors always.
#define RGPU_DIAG_LOG_(lvl, ...)                                   \
  do {                                                             \
    if (REXCVAR_GET(log_diagnostics))                              \
      REX_LOG_IMPL(::renut::gpu::log::Gpu, lvl, __VA_ARGS__);      \
  } while (0)
#define RGPU_TRACE(...) RGPU_DIAG_LOG_(spdlog::level::trace, __VA_ARGS__)
#define RGPU_DEBUG(...) RGPU_DIAG_LOG_(spdlog::level::debug, __VA_ARGS__)
#define RGPU_INFO(...) RGPU_DIAG_LOG_(spdlog::level::info, __VA_ARGS__)
#define RGPU_WARN(...) RGPU_DIAG_LOG_(spdlog::level::warn, __VA_ARGS__)
#define RGPU_ERROR(...) REXLOG_CAT_ERROR(::renut::gpu::log::Gpu, __VA_ARGS__)
