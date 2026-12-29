// Copyright 2026 The Lynxtron Authors. All rights reserved.
// Licensed under the Apache License Version 2.0.
// Adapted from icecreamx10/lynxtron's experimental GTK4 window (see README).

#include "shell/api/linux/gtk/native_window_gtk.h"

#include <gtk/gtk.h>

#include <algorithm>
#include <memory>
#include <string>

#include "base/functional/bind.h"
#include "base/strings/stringprintf.h"
#include "base/task/single_thread_task_runner.h"
#include "shell/app/application.h"
#include "shell/app/native_window.h"

namespace lynxtron {

bool EnsureGtkDisplay() {
  static const bool initialized = [] {
    // Wayland uses the program name to group windows. A scoped npm package
    // name contains characters that are invalid in a desktop file identifier.
    auto name = Application::Get()->GetName();
    if (!g_get_application_name()) {
      g_set_application_name(name.c_str());
    }
    for (auto& c : name) {
      if (!(g_ascii_isalnum(c) || c == '-' || c == '.')) {
        c = '_';
      }
    }
    g_set_prgname(name.c_str());
    return gtk_init_check();
  }();
  return initialized && gdk_display_get_default();
}

namespace {

class NativeWindowGtk final : public NativeWindow {
 public:
  NativeWindowGtk(const gin_helper::Dictionary& options, NativeWindow* parent)
      : NativeWindow(options, parent),
        bounds_(0, 0, width(), height()),
        normal_bounds_(bounds_) {
    widget_ = gtk_window_new();
    content_ = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_window_set_child(window(), content_);
    gtk_window_set_default_size(window(), width(), height());
    gtk_window_set_decorated(window(), frame());
    gtk_window_set_resizable(window(), resizable());
    gtk_window_set_deletable(window(), closable());
    gtk_window_set_modal(window(), is_modal());
    SetParentWindow(parent);
    if (transparent()) {
      SetBackgroundColor(0);
    }

    g_signal_connect(widget_, "close-request",
                     G_CALLBACK(+[](GtkWindow*, gpointer data) -> gboolean {
                       static_cast<NativeWindowGtk*>(data)->Close();
                       return TRUE;
                     }),
                     this);
    g_signal_connect(widget_, "notify::is-active",
                     G_CALLBACK(+[](GObject*, GParamSpec*, gpointer data) {
                       auto* self = static_cast<NativeWindowGtk*>(data);
                       if (self->IsFocused()) {
                         self->NotifyWindowFocus();
                       } else {
                         self->NotifyWindowBlur();
                       }
                     }),
                     this);
    g_signal_connect(widget_, "realize",
                     G_CALLBACK(+[](GtkWidget*, gpointer data) {
                       static_cast<NativeWindowGtk*>(data)->Attach();
                     }),
                     this);
    g_signal_connect(widget_, "unrealize",
                     G_CALLBACK(+[](GtkWidget*, gpointer data) {
                       static_cast<NativeWindowGtk*>(data)->Detach();
                     }),
                     this);
  }

  ~NativeWindowGtk() override { DestroyWidget(); }

  void Close() override {
    if (widget_ && closable() && !closing_) {
      closing_ = true;
      NotifyWindowCloseButtonClicked();
      closing_ = false;
    }
  }
  void CloseImmediately() override {
    if (IsClosed()) {
      return;
    }
    // Stop Lynx and detach the input controllers before releasing GTK's GL
    // consumer. The renderer owns a display context independent of the window.
    NotifyWindowClosed();
    DestroyWidget();
  }
  void Focus(bool focus) override {
    if (focus && focusable_) {
      gtk_window_present(window());
    }
    if (!focus) {
      gtk_window_set_focus(window(), nullptr);
    }
  }
  bool IsFocused() override { return gtk_window_is_active(window()); }
  void Show() override {
    const bool was_visible = IsVisible();
    gtk_window_present(window());
    if (!was_visible) {
      NotifyWindowShow();
    }
  }
  void ShowInactive() override {
    if (IsVisible()) {
      return;
    }
    gtk_widget_set_visible(widget_, true);
    NotifyWindowShow();
  }
  void Hide() override {
    if (!IsVisible()) {
      return;
    }
    gtk_widget_set_visible(widget_, false);
    NotifyWindowHide();
  }
  bool IsVisible() override {
    return widget_ && gtk_widget_get_visible(widget_);
  }
  bool IsEnabled() override { return gtk_widget_get_sensitive(widget_); }
  void SetEnabled(bool enabled) override {
    gtk_widget_set_sensitive(widget_, enabled);
  }
  void Maximize() override {
    if (maximizable()) {
      gtk_window_maximize(window());
    }
  }
  void Unmaximize() override { gtk_window_unmaximize(window()); }
  bool IsMaximized() const override { return maximized_; }
  void Minimize() override {
    if (minimizable()) {
      gtk_window_minimize(window());
    }
  }
  void Restore() override { gtk_window_unminimize(window()); }
  bool IsMinimized() const override { return minimized_; }
  void SetFullScreen(bool fullscreen) override {
    if (fullscreen && fullscreenable_) {
      gtk_window_fullscreen(window());
    }
    if (!fullscreen) {
      gtk_window_unfullscreen(window());
    }
  }
  bool IsFullscreen() const override { return fullscreen_; }

  // GTK sizes are logical client sizes. Global positions are chosen by the
  // compositor; never report a requested position as an observed one.
  void SetBounds(const gfx::Rect& bounds, bool animate) override {
    const auto size = GetSizeConstraints().ClampSize(bounds.size());
    gtk_window_set_default_size(window(), std::max(1, size.width()),
                                std::max(1, size.height()));
    if (!gtk_widget_get_mapped(widget_)) {
      bounds_.set_size(size);
      normal_bounds_ = bounds_;
    }
  }
  gfx::Rect GetBounds() const override { return bounds_; }
  gfx::Rect GetNormalBounds() const override { return normal_bounds_; }
  float GetDevicePixelRatio() const override {
    return gtk_widget_get_scale_factor(content_);
  }
  void SetSizeConstraints(const SizeConstraints& constraints) override {
    NativeWindow::SetSizeConstraints(constraints);
    ApplyGeometry();
  }
  void SetContentSizeConstraints(const SizeConstraints& constraints) override {
    NativeWindow::SetContentSizeConstraints(constraints);
    ApplyGeometry();
  }
  void SetResizable(bool enabled) override {
    set_resizable(enabled);
    gtk_window_set_resizable(window(), enabled);
  }
  bool IsResizable() const override { return resizable(); }
  void MoveTop() override { Focus(true); }
  void SetMovable(bool enabled) override { movable_ = enabled; }
  bool IsMovable() const override { return movable_; }
  void SetMinimizable(bool enabled) override { set_minimizable(enabled); }
  bool IsMinimizable() const override { return minimizable(); }
  void SetMaximizable(bool enabled) override { set_maximizable(enabled); }
  bool IsMaximizable() const override { return maximizable(); }
  void SetFullScreenable(bool enabled) override { fullscreenable_ = enabled; }
  bool IsFullScreenable() const override { return fullscreenable_; }
  void SetClosable(bool enabled) override {
    set_closable(enabled);
    gtk_window_set_deletable(window(), enabled);
  }
  bool IsClosable() const override { return closable(); }
  void SetTitle(const std::string& title) override {
    gtk_window_set_title(window(), title.c_str());
  }
  std::string GetTitle() const override {
    const char* title = gtk_window_get_title(window());
    return title ? title : "";
  }
  void SetBackgroundColor(SkColor color) override {
    NativeWindow::SetBackgroundColor(color);
    if (!background_) {
      background_ = gtk_css_provider_new();
      gtk_style_context_add_provider(gtk_widget_get_style_context(widget_),
                                     GTK_STYLE_PROVIDER(background_),
                                     GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    }
    const auto css = base::StringPrintf(
        "window { background-color: #%02x%02x%02x%02x; }", (color >> 16) & 255,
        (color >> 8) & 255, color & 255, color >> 24);
    gtk_css_provider_load_from_data(background_, css.c_str(), -1);
  }
  void SetSimpleFullScreen(bool enabled) override { SetFullScreen(enabled); }
  bool IsSimpleFullScreen() override { return IsFullscreen(); }
  void SetOpacity(double opacity) override {
    gtk_widget_set_opacity(widget_, std::clamp(opacity, 0.0, 1.0));
  }
  double GetOpacity() override { return gtk_widget_get_opacity(widget_); }
  void SetFocusable(bool enabled) override {
    focusable_ = enabled;
    gtk_widget_set_focusable(widget_, enabled);
    gtk_widget_set_can_focus(content_, enabled);
  }
  bool IsFocusable() const override { return focusable_; }
  void SetParentWindow(NativeWindow* parent) override {
    auto* handle = parent && !parent->IsWindowless()
                       ? parent->GetNativeWindowHandle()
                       : nullptr;
    gtk_window_set_transient_for(window(),
                                 handle ? GTK_WINDOW(handle) : nullptr);
  }
  NativeWindowHandle GetNativeWindowHandle() const override { return widget_; }

  // No portable toplevel protocol for these requests on GTK4/Wayland.
  void SetAlwaysOnTop(ui::ZOrderLevel, const std::string&, int) override {}
  ui::ZOrderLevel GetZOrderLevel() const override {
    return ui::ZOrderLevel::kNormal;
  }
  void Center() override {}
  void FlashFrame(bool) override {}
  void SetSkipTaskbar(bool) override {}
  void SetExcludedFromShownWindowsMenu(bool) override {}
  bool IsExcludedFromShownWindowsMenu() override { return false; }
  void SetHasShadow(bool) override {}
  bool HasShadow() override { return frame(); }
  void SetProgressBar(double, ProgressState) override {}
  void SetVisibleOnAllWorkspaces(bool, bool, bool) override {}
  bool IsVisibleOnAllWorkspaces() override { return false; }

 private:
  GtkWindow* window() const { return GTK_WINDOW(widget_); }
  void Attach() {
    surface_ = gtk_native_get_surface(GTK_NATIVE(widget_));
    clock_ = gtk_widget_get_frame_clock(widget_);
    g_signal_connect(surface_, "notify::state",
                     G_CALLBACK(+[](GObject*, GParamSpec*, gpointer data) {
                       static_cast<NativeWindowGtk*>(data)->UpdateState();
                     }),
                     this);
    // Run after GTK has allocated the client area. No continuous tick source.
    g_signal_connect_after(clock_, "layout",
                           G_CALLBACK(+[](GdkFrameClock*, gpointer data) {
                             static_cast<NativeWindowGtk*>(data)->UpdateSize();
                           }),
                           this);
  }
  void Detach() {
    if (clock_) {
      g_signal_handlers_disconnect_by_data(clock_, this);
    }
    if (surface_) {
      g_signal_handlers_disconnect_by_data(surface_, this);
    }
    clock_ = nullptr;
    surface_ = nullptr;
  }
  void DestroyWidget() {
    if (!widget_) {
      return;
    }
    Detach();
    g_signal_handlers_disconnect_by_data(widget_, this);
    gtk_window_destroy(window());
    widget_ = nullptr;
    content_ = nullptr;
    g_clear_object(&background_);
  }
  void ApplyGeometry() {
    auto min = GetContentMinimumSize();
    gtk_widget_set_size_request(content_, min.width(), min.height());
  }
  void UpdateSize() {
    const gfx::Size size(gtk_widget_get_width(content_),
                         gtk_widget_get_height(content_));
    const auto scale = GetDevicePixelRatio();
    if (size.IsEmpty() || (size == bounds_.size() && scale == scale_)) {
      return;
    }
    scale_ = scale;
    bounds_.set_size(size);
    if (IsNormal()) {
      normal_bounds_ = bounds_;
    }
    // Resize handlers can run JS and close the window. Leave GTK layout
    // before entering them and coalesce repeated allocations.
    if (resize_pending_) {
      return;
    }
    resize_pending_ = true;
    base::SingleThreadTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE,
        base::BindOnce(
            [](base::WeakPtr<NativeWindow> weak) {
              if (!weak || weak->IsClosed()) {
                return;
              }
              static_cast<NativeWindowGtk*>(weak.get())->resize_pending_ =
                  false;
              weak->NotifyWindowResize();
              if (weak && !weak->IsClosed()) {
                weak->NotifyWindowResized();
              }
            },
            GetWeakPtr()));
  }
  void UpdateState() {
    auto state = gdk_toplevel_get_state(GDK_TOPLEVEL(surface_));
    const bool maximized = state & GDK_TOPLEVEL_STATE_MAXIMIZED;
    const bool minimized = state & GDK_TOPLEVEL_STATE_MINIMIZED;
    const bool fullscreen = state & GDK_TOPLEVEL_STATE_FULLSCREEN;
    if (maximized != maximized_) {
      maximized_ = maximized;
      maximized ? NotifyWindowMaximize() : NotifyWindowUnmaximize();
      if (IsClosed()) {
        return;
      }
    }
    if (minimized != minimized_) {
      minimized_ = minimized;
      minimized ? NotifyWindowMinimize() : NotifyWindowRestore();
      if (IsClosed()) {
        return;
      }
    }
    if (fullscreen != fullscreen_) {
      fullscreen_ = fullscreen;
      fullscreen ? NotifyWindowEnterFullScreen()
                 : NotifyWindowLeaveFullScreen();
    }
  }
  gfx::Rect ContentBoundsToWindowBounds(const gfx::Rect& rect) const override {
    return rect;
  }
  gfx::Rect WindowBoundsToContentBounds(const gfx::Rect& rect) const override {
    return rect;
  }

  GtkWidget* widget_ = nullptr;
  GtkWidget* content_ = nullptr;
  GtkCssProvider* background_ = nullptr;
  GdkSurface* surface_ = nullptr;
  GdkFrameClock* clock_ = nullptr;
  gfx::Rect bounds_;
  gfx::Rect normal_bounds_;
  float scale_ = 1;
  bool closing_ = false;
  bool resize_pending_ = false;
  bool maximized_ = false;
  bool minimized_ = false;
  bool fullscreen_ = false;
  bool movable_ = true;
  bool fullscreenable_ = true;
  bool focusable_ = true;
};

}  // namespace

NativeWindow* NativeWindow::Create(const gin_helper::Dictionary& options,
                                   NativeWindow* parent) {
  return new NativeWindowGtk(options, parent);
}

}  // namespace lynxtron
