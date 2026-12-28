#pragma once

#include "cgpui/ui/keyed_widget_tree.hpp"
#include "cgpui/ui/view.hpp"
#include "cgpui/renderer/effect_program.hpp"

#include <cstdint>

namespace lab {
struct ProgressColors {
  cgpui::Color fill{0, 1, 0, 1};
  cgpui::Color track{0, 0, 1, 1};
};

enum class ProgressKey { none, slider, value };

struct ProgressLayout {
  float slider_width = 200;
  bool show_hint = true;
  bool fine_adjust = false;
  bool grouped = false;
  bool column = false;
  float gap = 8;
  ProgressKey slider = ProgressKey::slider;
  ProgressKey number = ProgressKey::none;
  bool number_first = false;
};

class Progress final : public cgpui::View {
 public:
  [[nodiscard]] int percent() const;
  [[nodiscard]] std::uint64_t edit_revision() const;
  void set_percent(int value);
  void pause_input(bool paused);
  void focus_slider_on_install();
  void set_colors(ProgressColors colors);
  // Stage without invoking the platform. True if old controls need retirement.
  bool set_layout(ProgressLayout layout);
  void retire_controls(const cgpui::ViewContext& context);
  void set_effect(cgpui::EffectHandle program, bool required = false);
  cgpui::AnyElement render(cgpui::ViewContext& context) override;
  void paint(cgpui::PaintList& list, cgpui::Size viewport) override;
  cgpui::EventResult handle_event(
      const cgpui::PlatformEvent& event, const cgpui::ViewContext& context) override;

 private:
  [[nodiscard]] int key_step() const;
  void arrange(cgpui::Size viewport, float gap);
  void sync_number(const cgpui::ViewContext& context);
  cgpui::EventResult edit_number(const cgpui::PlatformEvent&, const cgpui::ViewContext&);
  void paint_slider(cgpui::PaintList& list) const;
  cgpui::KeyedWidgetTree tree_;
  int percent_ = 25;
  std::uint64_t edit_revision_ = 0;
  bool paused_ = false;
  cgpui::ElementId bar_id_;
  cgpui::PaintOrigin gap_origin_ = cgpui::PaintOrigin::scene;
  bool require_effect_ = false;
  cgpui::ElementId slider_id_;
  cgpui::ElementId number_id_;
  bool dragging_ = false;
  bool focused_ = false;
  bool focus_on_install_ = false;
  bool editing_ = false;
  bool composing_ = false;
  std::string number_text_;
  cgpui::Rect track_;
  cgpui::Rect controls_;
  cgpui::Rect number_;
  cgpui::Rect bar_;
  cgpui::Color surface_;
  ProgressColors colors_;
  ProgressLayout layout_;
  cgpui::EffectHandle effect_;
};
} // namespace lab
