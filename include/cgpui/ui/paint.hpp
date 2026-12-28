#pragma once

#include "cgpui/core/entity.hpp"
#include "cgpui/core/geometry.hpp"
#include "cgpui/core/window_title_bar.hpp"
#include "cgpui/platform/clipboard.hpp"
#include "cgpui/platform/platform.hpp"
#include "cgpui/renderer/renderer.hpp"
#include "cgpui/ui/element.hpp"
#include "cgpui/ui/effect_paint.hpp"
#include "cgpui/ui/paint_sample.hpp"
#include "cgpui/ui/style.hpp"
#include "cgpui/ui/text.hpp"

#include <any>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

namespace cgpui {
namespace detail { struct PaintTrace; }

enum class PaintCommandKind {
  solid_rect,
  rounded_rect,
  box_shadow,
  backdrop_blur,
  text,
  text_selection,
  text_caret,
  image,
  effect,
};

struct RoundedRect {
  Rect rect;
  Color color;
  BorderRadii radius;
  bool fill_enabled = true;
  std::optional<Color> border_color;
  float border_width = 0.0F;
};

struct BoxShadowPaint {
  Rect bounds;
  BoxShadow shadow;
  BorderRadii radius;
};

struct BackdropBlurPaint {
  Rect bounds;
  BorderRadii radius;
  float blur_radius = 0.0F;
  std::optional<Color> tint;
};

struct TextPaint {
  Rect bounds;
  Color color;
  FontDescriptor font;
  std::string content;
  std::size_t byte_length = 0;
  float font_size = 16.0F;
  DpiScale scale;
  float device_font_size = 16.0F;
  std::vector<TextGlyphPaint> glyphs;
  std::vector<TextWrapLine> lines;
  std::vector<RichTextRun> rich_text_runs;
  std::vector<RichTextInlineImageRun> rich_text_inline_images;
};

struct TextSelectionPaint {
  Rect rect;
  Color color;
  TextSelectionRange range;
  float font_size = 16.0F;
};

struct TextCaretPaint {
  Rect rect;
  Color color;
  std::size_t byte_offset = 0;
  float font_size = 16.0F;
};

struct ImagePaint {
  Rect bounds;
  ImageAssetDescriptor asset;
  std::optional<Rect> source_rect;
  std::optional<Color> tint;
  ImageSamplingMode sampling = ImageSamplingMode::linear;
  std::shared_ptr<const ScenePass> scene;
  std::shared_ptr<const ImageFilter> filter;
  std::shared_ptr<const MeshPass> mesh;
  std::shared_ptr<const ComputePass> compute;
  std::shared_ptr<const NativePass> native_pass;
};

// `rect` is the caret (the composition caret while composing);
// `composition_rect` the caret before the composition text, if composing.
struct ImeCandidateRect {
  ElementId element_id;
  Rect rect;
  std::size_t byte_offset = 0;
  std::optional<Rect> composition_rect;
};

struct PaintCommand {
  PaintCommandKind kind = PaintCommandKind::solid_rect;
  SolidRect solid_rect;
  RoundedRect rounded_rect;
  BoxShadowPaint box_shadow;
  BackdropBlurPaint backdrop_blur;
  TextPaint text;
  TextSelectionPaint text_selection;
  TextCaretPaint text_caret;
  ImagePaint image;
  std::shared_ptr<const EffectPaint> effect;
  std::optional<Rect> clip_rect;
  RendererClipStackRecord clip_stack;
  RendererCompositionStackRecord composition_stack;
  PaintMetadata metadata;
};

class PaintList {
 public:
  void clear();
  void set_scale(DpiScale scale);
  [[nodiscard]] DpiScale scale() const;
  void push_clip(Rect rect);
  void pop_clip();
  void push_metadata(PaintMetadata metadata);
  void pop_metadata();
  void fill_rect(Rect rect, Color color);
  void draw_effect(Rect bounds, EffectHandle program, const ShaderParams& params,
                   Color fallback, float time = 0);
  void fill_rounded_rect(Rect rect, Color color, BorderRadii radius);
  void fill_stroked_rounded_rect(
      Rect rect,
      Color fill_color,
      BorderRadii radius,
      Color border_color,
      float border_width);
  void stroke_rounded_rect(
      Rect rect,
      Color border_color,
      BorderRadii radius,
      float border_width);
  void draw_box_shadow(Rect bounds, BoxShadow shadow, BorderRadii radius = {});
  // Blurs what was painted before it inside the rounded rect; paint the
  // overlay's own fill after it. `blur_radius` is a standard deviation.
  void draw_backdrop_blur(
      Rect bounds,
      BorderRadii radius,
      float blur_radius,
      std::optional<Color> tint = std::nullopt);
  void fill_text(
      Rect bounds,
      Color color,
      std::string_view text,
      FontDescriptor font = {},
      float font_size = 16.0F);
  // Consume an intact measurement at this list's scale. In particular,
  // a horizontal slice cannot be remeasured from its bytes alone.
  void fill_measured_text(Rect bounds, Color color, TextMeasurement measurement);
  void fill_rich_text(
      Rect bounds,
      Color color,
      std::string_view text,
      std::span<const RichTextRun> rich_text_runs,
      std::span<const RichTextInlineImageRun> inline_images = {},
      FontDescriptor font = {},
      float font_size = 16.0F);
  void fill_text_selection(
      Rect rect,
      Color color,
      TextSelectionRange range,
      float font_size = 16.0F);
  void fill_text_caret(
      Rect rect,
      Color color,
      std::size_t byte_offset,
      float font_size = 16.0F);
  void draw_image(
      Rect bounds,
      ImageAssetDescriptor asset,
      std::optional<Rect> source_rect = std::nullopt,
      std::optional<Color> tint = std::nullopt,
      ImageSamplingMode sampling = ImageSamplingMode::linear);
  [[nodiscard]] bool draw_scene(Rect bounds, ImageAssetId id,
      const std::shared_ptr<const ScenePass>& scene, DpiScale scale);
  [[nodiscard]] bool draw_filter(Rect bounds, ImageAssetId id,
      const std::shared_ptr<const ImageFilter>& filter,
      ImageSamplingMode sampling = ImageSamplingMode::linear);
  [[nodiscard]] bool draw_mesh(Rect bounds, ImageAssetId id,
      std::shared_ptr<const MeshPass> mesh,
      ImageSamplingMode sampling = ImageSamplingMode::linear);
  [[nodiscard]] bool draw_compute(Rect bounds, ImageAssetId id,
      std::shared_ptr<const ComputePass> compute,
      ImageSamplingMode sampling = ImageSamplingMode::linear);
  [[nodiscard]] bool draw_native(Rect bounds, ImageAssetId id,
      std::shared_ptr<const NativePass> pass,
      ImageSamplingMode sampling = ImageSamplingMode::linear);
  void upload_image(const ImageAsset& image);
  void upload_image(ImageAsset&& image) = delete;
  void invalidate_image(ImageAssetId asset_id);
  [[nodiscard]] std::span<const ImageAsset* const> image_uploads() const;
  [[nodiscard]] std::span<const ImageAssetId> image_invalidations() const;
  // Client title bar regions; bounds pass through the current transform and
  // clip, like the paint commands around them.
  void add_window_control_region(WindowControlArea area, Rect bounds);
  [[nodiscard]] std::span<const WindowControlRegion> window_control_regions()
      const;
  void set_text_measurement_cache(TextMeasurementCache* cache);
  [[nodiscard]] std::span<const PaintCommand> commands() const;

 private:
  void append_text(TextPaint text);
  void append_rounded_rect(
      Rect rect,
      Color fill_color,
      BorderRadii radius,
      bool fill_enabled,
      std::optional<Color> border_color,
      float border_width);

  std::vector<PaintCommand> commands_;
  friend class FrameObserver;
  friend class TextCompositionLayout;
  friend struct detail::PaintTrace;
  friend struct RuntimePaintReservation;
  std::vector<PaintSample> paint_samples_;
  std::size_t paint_sample_limit_ = 0;
  bool paint_samples_incomplete_ = false;
  std::vector<const ImageAsset*> image_uploads_;
  std::vector<ImageAssetId> image_invalidations_;
  std::vector<WindowControlRegion> window_control_regions_;
  std::vector<Rect> clip_stack_;
  std::vector<PaintMetadata> metadata_stack_;
  DpiScale scale_;
  TextMeasurementCache* text_measurement_cache_ = nullptr;
};


} // namespace cgpui
