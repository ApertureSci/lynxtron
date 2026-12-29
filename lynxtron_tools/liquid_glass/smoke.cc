// Copyright 2026 The Lynxtron Authors. All rights reserved.
// Licensed under the Apache License Version 2.0.
#include <EGL/egl.h>
#include <GL/gl.h>

#include <cassert>
#include <cstdio>
#include <skity/gpu/gpu_context_gl.hpp>
#include <skity/graphic/bitmap.hpp>
#include <skity/render/canvas.hpp>
#include <vector>

#ifdef NDEBUG
#error "Run the pixel checks with assertions enabled"
#endif

namespace {
constexpr int width = 512, height = 272;
using skity::Rect;

void Scene(skity::Canvas* canvas, int scale) {
  canvas->Save();
  canvas->Scale(scale, scale);
  skity::Paint paint;
  paint.SetColor(skity::Color_BLACK);
  canvas->DrawRect(Rect::MakeWH(width, height), paint);
  for (int i = 0; i < 3; ++i) {
    int left = 8 + i * 168;
    paint.SetColor(skity::Color_WHITE);
    canvas->DrawRect(Rect::MakeXYWH(left + 80, 0, 80, height), paint);
    for (int j = 0; j < 2; ++j) {
      int top = j * 136 + 10;
      skity::GlassStyle style;
      style.tint = i * .5f;
      style.dark = j != 0;
      canvas->DrawLiquidGlass(Rect::MakeXYWH(left, top, 160, 116), 48, style);
      paint.SetColor(skity::Color_RED);
      canvas->DrawRect(Rect::MakeXYWH(left + 75, top + 54, 10, 8), paint);
    }
  }
  // On the straight left edge, depth 3.5 maps to 3.5+25.2 points inward.
  paint.SetColor(skity::Color_BLACK);
  canvas->DrawRect(Rect::MakeXYWH(8, 10, 52, 78), paint);
  paint.SetColor(skity::Color_WHITE);
  canvas->DrawRect(Rect::MakeXYWH(32, 54, 9, 9), paint);
  canvas->Save();
  canvas->ClipRect(Rect::MakeXYWH(8, 10, 52, 78));
  canvas->Translate(8, 10);
  skity::GlassStyle sharp;
  sharp.blur = 0;
  sharp.tint = 0;
  canvas->DrawLiquidGlass(Rect::MakeWH(160, 116), 48, sharp);
  canvas->Restore();
  canvas->Restore();
  canvas->Flush();
}

template <class Pixel>
void Verify(const char* name, int scale, Pixel pixel) {
  auto red = [&](int x, int y) { return int(ColorGetR(pixel(x, y))); };
  std::printf("%s @%dx: light %d %d %d dark %d %d %d\n", name, scale,
              red(40, 68), red(208, 68), red(376, 68), red(128, 204),
              red(296, 204), red(464, 204));
  assert(red(8, 10) == 0);
  assert(red(11, 58) > 150 && red(12, 58) > 150);
  assert(red(18, 58) < 110);
  assert(pixel(88, 68) == skity::Color_RED);
  assert(red(40, 68) < red(208, 68) && red(208, 68) < red(376, 68));
  assert(red(128, 204) > red(296, 204) && red(296, 204) > red(464, 204));
  assert(red(208, 68) >= 131 && red(208, 68) <= 136);
  assert(red(254, 48) > red(208, 68));
}
void VerifySoftware(int scale) {
  skity::Bitmap bitmap(width * scale, height * scale,
                       skity::AlphaType::kPremul_AlphaType);
  auto cpu = skity::Canvas::MakeSoftwareCanvas(&bitmap);
  Scene(cpu.get(), scale);
  Verify("software", scale,
         [&](int x, int y) { return bitmap.GetPixel(x * scale, y * scale); });
}

void VerifyGL(skity::GPUContext* gpu, int scale) {
  skity::GPUSurfaceDescriptorGL desc{};
  desc.backend = skity::GPUBackendType::kOpenGL;
  desc.width = width * scale;
  desc.height = height * scale;
  desc.sample_count = 1;
  desc.content_scale = 1;
  desc.surface_type = skity::GLSurfaceType::kFramebuffer;
  desc.gl_id = 0;
  desc.has_stencil_attachment = true;
  auto surface = gpu->CreateSurface(&desc);
  assert(surface);
  Scene(surface->LockCanvas(), scale);
  surface->Flush();
  std::vector<unsigned char> pixels(desc.width * desc.height * 4);
  glReadPixels(0, 0, desc.width, desc.height, GL_RGBA, GL_UNSIGNED_BYTE,
               pixels.data());
  assert(glGetError() == GL_NO_ERROR);
  Verify("GL", scale, [&](int x, int y) {
    auto* p =
        &pixels[4 * ((desc.height - y * scale - 1) * desc.width + x * scale)];
    return skity::ColorSetARGB(p[3], p[0], p[1], p[2]);
  });
}
}  // namespace

int main() {
  for (int scale : {1, 2}) VerifySoftware(scale);
  EGLDisplay display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
  assert(eglInitialize(display, nullptr, nullptr));
  assert(eglBindAPI(EGL_OPENGL_API));
  EGLint attrs[] = {EGL_SURFACE_TYPE,
                    EGL_PBUFFER_BIT,
                    EGL_RENDERABLE_TYPE,
                    EGL_OPENGL_BIT,
                    EGL_STENCIL_SIZE,
                    8,
                    EGL_RED_SIZE,
                    8,
                    EGL_GREEN_SIZE,
                    8,
                    EGL_BLUE_SIZE,
                    8,
                    EGL_NONE};
  EGLConfig config;
  EGLint count;
  assert(eglChooseConfig(display, attrs, &config, 1, &count) && count);
  auto context = eglCreateContext(display, config, EGL_NO_CONTEXT, nullptr);
  for (int scale : {1, 2}) {
    EGLint size[] = {EGL_WIDTH, width * scale, EGL_HEIGHT, height * scale,
                     EGL_NONE};
    auto buffer = eglCreatePbufferSurface(display, config, size);
    assert(eglMakeCurrent(display, buffer, buffer, context));
    std::printf("GL: %s\n", glGetString(GL_RENDERER));
    auto gpu =
        skity::GLContextCreate(reinterpret_cast<void*>(eglGetProcAddress));
    assert(gpu);
    VerifyGL(gpu.get(), scale);
    gpu.reset();
    assert(eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE,
                          EGL_NO_CONTEXT));
    eglDestroySurface(display, buffer);
  }
  eglDestroyContext(display, context);
  eglTerminate(display);
}
