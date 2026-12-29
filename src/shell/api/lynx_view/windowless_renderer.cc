// Copyright 2025 The Lynxtron Authors. All rights reserved.
// Licensed under the Apache License Version 2.0 that can be found in the
// LICENSE file in the root directory of this source tree.

#include "shell/api/lynx_view/windowless_renderer.h"

#include <chrono>
#include <cstring>
#include <limits>
#include <memory>
#include <utility>

#include "base/functional/bind.h"
#include "base/synchronization/lock.h"
#include "base/time/time.h"
#include "build/build_config.h"
#include "lynx/platform/embedder/public/lynx_windowless_renderer.h"
#if BUILDFLAG(IS_LINUX)
#include "lynx/platform/embedder/public/capi/lynx_windowless_renderer_capi.h"
#endif
#include "shell/api/lynx_view/default_windowless_manager.h"
#include "shell/common/global_thread.h"

namespace lynxtron {
namespace {

#if BUILDFLAG(IS_LINUX)
bool RunsOnLynxtronUIThread(void* user_data) {
  return GlobalThread::CurrentlyOn(GlobalThread::UI);
}

void PostLynxWindowlessUITask(lynx_task_t task,
                              uint64_t target_time_nanoseconds,
                              void* user_data) {
  uint64_t now_nanoseconds = static_cast<uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(
          std::chrono::steady_clock::now().time_since_epoch())
          .count());
  base::TimeDelta delay =
      target_time_nanoseconds > now_nanoseconds
          ? base::Nanoseconds(target_time_nanoseconds - now_nanoseconds)
          : base::TimeDelta();

  GlobalThread::GetUIThreadTaskRunner()->PostDelayedTask(
      FROM_HERE,
      base::BindOnce(
          [](lynx_task_t task) {
            static_cast<void>(lynx_windowless_run_ui_task(task));
          },
          task),
      delay);
}
#endif

class WindowlessRenderer final : public lynx::pub::LynxWindowlessRenderer {
 public:
  explicit WindowlessRenderer(WindowlessManager::PaintCallback paint)
      : LynxWindowlessRenderer(paint ? kRendererTypeSoftware
                                     : kRendererTypeAccelerated),
        paint_(std::move(paint)) {}

  bool OnSoftwarePresentV2(const void* allocation,
                           size_t row_bytes,
                           size_t height,
                           lynx_color_type_e format) override {
    if (!paint_ || !allocation || !height || !row_bytes ||
        row_bytes > std::numeric_limits<size_t>::max() / height) {
      return false;
    }
    // Clay owns the pixels only during presentation on Raster. If UI falls
    // behind, replace the pending frame instead of queuing more bitmaps.
    base::AutoLock guard(lock_);
    const bool post = pending_.empty();
    pending_.resize(row_bytes * height);
    std::memcpy(pending_.data(), allocation, pending_.size());
    stride_ = row_bytes;
    bgra_ = format == kLynxColorTypeBGRA_8888;
    if (post) {
      GlobalThread::GetUIThreadTaskRunner()->PostTask(
          FROM_HERE,
          base::BindOnce(
              [](std::weak_ptr<LynxWindowlessRenderer> weak) {
                if (auto renderer = weak.lock()) {
                  static_cast<WindowlessRenderer*>(renderer.get())->Paint();
                }
              },
              weak_from_this()));
    }
    return true;
  }

  bool OnAcceleratedPresent() override {
    std::weak_ptr<lynx::pub::LynxWindowlessRenderer> renderer =
        weak_from_this();
    GlobalThread::GetUIThreadTaskRunner()->PostTask(
        FROM_HERE,
        base::BindOnce(
            [](std::weak_ptr<lynx::pub::LynxWindowlessRenderer> renderer) {
              if (auto locked_renderer = renderer.lock()) {
                lynx_accelerated_paint_info_t paint_info = {};
                locked_renderer->GetAcceleratedPaintInfo(&paint_info);
              }
            },
            std::move(renderer)));
    return true;
  }

  void OnPostTask(lynx_task_t task, uint64_t interval_nanoseconds) override {
    std::weak_ptr<lynx::pub::LynxWindowlessRenderer> renderer =
        weak_from_this();
    GlobalThread::GetUIThreadTaskRunner()->PostDelayedTask(
        FROM_HERE,
        base::BindOnce(
            [](std::weak_ptr<lynx::pub::LynxWindowlessRenderer> renderer,
               lynx_task_t task) {
              if (auto locked_renderer = renderer.lock()) {
                locked_renderer->RunTask(task);
              }
            },
            std::move(renderer), task),
        base::Nanoseconds(interval_nanoseconds));
  }

 private:
  void Paint() {
    std::vector<uint8_t> pixels;
    size_t stride;
    bool bgra;
    {
      base::AutoLock guard(lock_);
      pixels.swap(pending_);
      stride = stride_;
      bgra = bgra_;
    }
    paint_.Run(pixels, stride, pixels.size() / stride, bgra);
  }

  const WindowlessManager::PaintCallback paint_;
  base::Lock lock_;
  std::vector<uint8_t> pending_ GUARDED_BY(lock_);
  size_t stride_ GUARDED_BY(lock_) = 0;
  bool bgra_ GUARDED_BY(lock_) = false;
};

}  // namespace

#if BUILDFLAG(IS_LINUX)
void InitializeWindowlessGlobalUITaskRunner() {
  lynx_windowless_ui_task_runner_config_t config = {};
  config.struct_size = sizeof(config);
  config.runs_on_current_thread_callback = &RunsOnLynxtronUIThread;
  config.post_task_callback = &PostLynxWindowlessUITask;
  lynx_windowless_set_global_ui_task_runner(&config);
}
#endif

DefaultWindowlessManager::DefaultWindowlessManager(PaintCallback paint)
    : renderer_(std::make_shared<WindowlessRenderer>(std::move(paint))) {}

}  // namespace lynxtron
