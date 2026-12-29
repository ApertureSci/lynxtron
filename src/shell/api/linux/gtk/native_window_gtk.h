// Copyright 2026 The Lynxtron Authors. All rights reserved.
// Licensed under the Apache License Version 2.0.
#ifndef LYNXTRON_SHELL_API_LINUX_GTK_NATIVE_WINDOW_GTK_H_
#define LYNXTRON_SHELL_API_LINUX_GTK_NATIVE_WINDOW_GTK_H_

namespace lynxtron {

// Only initialize GTK for native windows. Explicit windowless instances work
// without a display, including in the very same executable.
bool EnsureGtkDisplay();
}  // namespace lynxtron

#endif
