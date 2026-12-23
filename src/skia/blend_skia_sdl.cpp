#include <SDL3/SDL_main.h>

// Blend benchmark: identical deterministic squares and transforms in both engines.

#include "benchmark_runner.hpp"
#include "cli_parser.hpp"
#include "blend_workload.hpp"
#include "skia_sdl_example.hpp"

// Skia headers (drawing)
#include "core/SkMatrix.h"
#include "core/SkPaint.h"
#include "core/SkRect.h"

#include <cmath>
#include <cstdint>
#include <iostream>
#include <memory>
#include <vector>

namespace {

void draw_rects_skia(
    SkCanvas *canvas, const std::vector<bench::RectData> &rects,
    const std::vector<bench::TransformData> *transforms = nullptr) {
  SkPaint paint;
  paint.setAntiAlias(true);
  paint.setStyle(SkPaint::kFill_Style);

  const bool apply_transforms =
      transforms && transforms->size() >= rects.size();

  constexpr float kDegToRad =
      0.01745329251994329576923690768489f; // pi/180

  constexpr std::array<SkBlendMode, bench::kBlendNames.size()> modes = {
#define BLEND_MODE(name, tvg_mode, skia_mode) SkBlendMode::k##skia_mode,
      BENCH_BLEND_MODES(BLEND_MODE)
#undef BLEND_MODE
  };
  for (size_t i = 0; i < rects.size(); ++i) {
    paint.setBlendMode(modes[bench::blend_mode_index(i)]);
    const auto &rect = rects[i];

    paint.setColor(SkColorSetARGB(rect.a, rect.r, rect.g, rect.b));

    if (!apply_transforms) {
      canvas->drawRect(SkRect::MakeXYWH(rect.x, rect.y, rect.w, rect.h), paint);
      continue;
    }

    const auto &t = (*transforms)[i];

    const float cx = rect.x + rect.w * 0.5f;
    const float cy = rect.y + rect.h * 0.5f;

    float a, b, c, d;
    if (t.rotation_deg == 0.0f) {
      a = t.scale;
      b = 0.0f;
      c = 0.0f;
      d = t.scale;
    } else {
      const float rad = t.rotation_deg * kDegToRad;
      const float cos_theta = std::cos(rad);
      const float sin_theta = std::sin(rad);

      a = cos_theta * t.scale;
      b = -sin_theta * t.scale;
      c = sin_theta * t.scale;
      d = cos_theta * t.scale;
    }

    // Rotate/scale around rect center, then translate by (dx,dy).
    const float tx = t.dx + cx - (a * cx + b * cy);
    const float ty = t.dy + cy - (c * cx + d * cy);

    SkMatrix m;
    m.setAll(a, b, tx, c, d, ty, 0, 0, 1);

    canvas->save();
    canvas->concat(m);
    canvas->drawRect(SkRect::MakeXYWH(rect.x, rect.y, rect.w, rect.h), paint);
    canvas->restore();
  }
}

class BlendbenchExample final : public bench::skiaexam::Example {
public:
  BlendbenchExample(const bench::CliOptions &opts)
      : seed_(opts.seed), scene_mode_(opts.scene_mode) {}

  std::size_t object_count() const override { return static_rects_.size(); }

  bool content(SkCanvas *canvas, uint32_t w, uint32_t h) override {
    (void)canvas;
    rect_config_.canvas_width = w;
    rect_config_.canvas_height = h;

    rect_config_.rect_count = bench::kBlendSquareCount;
    static_rects_ = bench::generate_blend_squares(seed_, rect_config_);

    return true;
  }

  bool update(SkCanvas *canvas, uint32_t elapsed) override {
    (void)canvas;
    const uint32_t frame_index = elapsed; // deterministic: use frame index

    bench::TransformGenConfig transform_config;
    if (scene_mode_ == bench::SceneMode::Default) {
      transform_config.max_rotation_deg = 0.0f;
    }

    if (scene_mode_ == bench::SceneMode::Default ||
        scene_mode_ == bench::SceneMode::Rotation) {
      transforms_ =
          bench::generate_transforms(seed_, frame_index,
                                         rect_config_.rect_count,
                                         transform_config);
      return true;
    }
    return false;
  }

  bool draw(SkCanvas *canvas) override {
    if (!canvas) {
      return false;
    }

    canvas->clear(SK_ColorTRANSPARENT);

    const std::vector<bench::RectData> *rects_ptr = nullptr;
    const std::vector<bench::TransformData> *transforms_ptr = nullptr;

    rects_ptr = &static_rects_;
    if (scene_mode_ == bench::SceneMode::Default ||
        scene_mode_ == bench::SceneMode::Rotation) {
      transforms_ptr = &transforms_;
    }

    draw_rects_skia(canvas, *rects_ptr, transforms_ptr);
    return true;
  }

private:
  uint64_t seed_ = 0;
  bench::SceneMode scene_mode_ = bench::SceneMode::Default;
  bench::RectGenConfig rect_config_{};
  std::vector<bench::RectData> static_rects_;
  std::vector<bench::TransformData> transforms_;
};

std::unique_ptr<bench::skiaexam::Window>
make_window_with_example(const bench::CliOptions &opts) {
  auto example = std::make_unique<BlendbenchExample>(opts);
  switch (opts.backend) {
  case bench::Backend::CPU:
    return std::make_unique<bench::skiaexam::SwWindow>(
        example.release(), opts.width, opts.height, "Blendbench");
  case bench::Backend::GL:
    return std::make_unique<bench::skiaexam::GlWindow>(
        example.release(), opts.width, opts.height, opts.vsync,
        "Blendbench");
  case bench::Backend::WebGPU:
    std::cerr << "Error: Skia WebGPU backend not implemented\n";
    return nullptr;
  }

  return nullptr;
}

int run_benchmark(const bench::CliOptions &opts) {
  auto window = make_window_with_example(opts);
  if (!window || !window->initialized || !window->window || !window->example) {
    return 1;
  }
  return bench::run_benchmark(opts, *window, "blend_all");
}

} // namespace

int main(int argc, char *argv[]) {
  bench::CliOptions opts = bench::parse_cli(argc, argv);

  if (!opts.valid) {
    std::cerr << "Error: " << opts.error_message << "\n";
    bench::print_usage(argv[0]);
    return 1;
  }

  std::cout << "Blendbench Skia SDL\n";
  std::cout << "Backend: " << bench::backend_name(opts.backend) << "\n";
  std::cout << "Scene:   " << bench::scene_mode_name(opts.scene_mode)
            << "\n";
  std::cout << "Seed:    " << opts.seed << "\n";
  std::cout << "VSync:   " << (opts.vsync ? "ON" : "OFF") << "\n";

  std::cout << "Squares: " << bench::kBlendSquareCount
            << " (17 modes x 250)\n";
  if (opts.output_path.empty()) {
    opts.output_path = std::string("blend_skia_") +
        bench::backend_name(opts.backend) + "_" + bench::get_timestamp() + ".json";
  }
  return run_benchmark(opts);
}
