#pragma once

#include "cgpui/ui/element_core.hpp"
#include "cgpui/ui/detail/flex_fragment_slots.hpp"
#include "cgpui/ui/flex_fragment.hpp"

#include <array>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace cgpui {
namespace grid_detail { struct FlexBox; }
enum class GridWhiteSpace;

class FixedSizeElement : public Element {
 public:
  explicit FixedSizeElement(Size preferred_size);

  [[nodiscard]] Size preferred_size() const;
  [[nodiscard]] LayoutOutput layout(LayoutInput input) const override;

 private:
  Size preferred_size_;
};

class VerticalStackElement : public Element {
 public:
  [[nodiscard]] float gap() const;
  void set_gap(float gap);
  // Size, padding, margin and paint style of the stack's own box.
  [[nodiscard]] const Style& box_style() const;
  void set_box_style(Style style);
  void append_child(std::unique_ptr<Element> child);
  [[nodiscard]] std::span<const std::unique_ptr<Element>> children() const;
  [[nodiscard]] LayoutOutput layout(LayoutInput input) const override;
  void inherit_text_style(const Style& style) override;
  [[nodiscard]] ElementId hit_test(Point point) const override;
  void paint(PaintList& paint_list) const override;

 protected:
  void offset_layout_children(Point delta) const override;

 private:
  float gap_ = 0.0F;
  Style box_style_;
  Style inherited_text_style_;
  std::vector<std::unique_ptr<Element>> children_;
};

enum class FlexDirection {
  row,
  column,
};

class FlexElement : public Element {
 public:
  explicit FlexElement(FlexDirection direction);
  explicit FlexElement(FlexStyle style);
  [[nodiscard]] const FlexStyle* css_style() const;
  void set_css_style(FlexStyle style);

  [[nodiscard]] FlexDirection direction() const;
  [[nodiscard]] float gap() const;
  void set_gap(float gap);
  [[nodiscard]] AlignItems align_items() const;
  void set_align_items(AlignItems align_items);
  [[nodiscard]] JustifyContent justify_content() const;
  void set_justify_content(JustifyContent justify_content);
  // Size, padding, margin and paint style of the flex container's own box.
  [[nodiscard]] const Style& box_style() const;
  void set_box_style(Style style);
  void append_child(std::unique_ptr<Element> child);
  // Removes by source order, independently of CSS visual order.
  std::unique_ptr<Element> remove_child(std::size_t index);
  // Adjacent text runs form one anonymous item; whitespace alone is skipped.
  void append_text(std::string_view text);
  void append_text(std::string_view text, GridWhiteSpace mode);
  // First/last CSS baseline from the border-box top (vertical: left).
  [[nodiscard]] std::optional<float> block_baseline(bool last) const;
  // Query after layout. Apply before/after in the containing flow.
  [[nodiscard]] Result<FlexBreakPlan> fragment_breaks(GridFragmentainer host = GridFragmentainer::page) const;
  [[nodiscard]] std::span<const std::unique_ptr<Element>> children() const;
  [[nodiscard]] LayoutOutput layout(LayoutInput input) const override;
  void inherit_text_style(const Style& style) override;
  [[nodiscard]] ElementId hit_test(Point point) const override;
  void paint(PaintList& paint_list) const override;

 protected:
  void offset_layout_children(Point delta) const override;

 private:
  FlexDirection direction_;
  std::optional<FlexStyle> css_;
  friend struct grid_detail::FlexBox;
  mutable std::unique_ptr<Style> grid_box_;
  mutable std::array<std::optional<float>, 2> block_baselines_;
  friend struct flex_detail::FragmentContext;
  mutable flex_detail::FragmentSlots fragment_slots_;
  // Whitespace-only runs have source positions but no child index of their own.
  struct SpaceRun { std::size_t slot; GridWhiteSpace mode; std::string text; };
  std::vector<SpaceRun> spaces_;
  std::string take_spaces(std::size_t slot, GridWhiteSpace mode);
  float gap_ = 0.0F;
  AlignItems align_items_ = AlignItems::start;
  JustifyContent justify_content_ = JustifyContent::start;
  Style box_style_;
  Style inherited_text_style_;
  std::vector<std::unique_ptr<Element>> children_;
};

} // namespace cgpui
