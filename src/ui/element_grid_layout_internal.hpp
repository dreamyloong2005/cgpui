#pragma once
#include "cgpui/ui/grid_lanes.hpp"
#include "element_grid_internal.hpp"
#include "element_stack_box_internal.hpp"
#include "element_grid_probe_cache_internal.hpp"
#include "element_grid_alignment_internal.hpp"
namespace cgpui::grid_detail {
[[nodiscard]] Style container_style(const GridElement& grid, LayoutInput& input);
void contain_grid_size(const GridElement& root, LayoutInput& input, const Style& box);
[[nodiscard]] const Element* unwrap(const Element* element, bool animations = true);
[[nodiscard]] const Style* box_style(const Element* e);
void set_css_minimum(Contribution& c, const Element& element, bool width, Size fit_max);
[[nodiscard]] float minimum_width(const Element* element, float maximum, DpiScale scale);
[[nodiscard]] std::optional<float> vertical_minimum(const Element& item, DpiScale scale);
[[nodiscard]] std::optional<float> text_baseline(const Element*, Size, DpiScale, bool last);
void constrain_css_item(LayoutConstraints& limits, const Element& element,
                        std::optional<Size> percentage_basis = {}, LayoutConstraints keywords = {});
class Layout {
 public:
  Layout(const GridElement& root, LayoutInput input, Style style);
  static void resolve_container_limits(const GridElement& root, LayoutInput& input, Style& style);
  static void resolve_item_edges(const Element& item, float basis, bool css);
  static void fit_signed_margins(const Element& item, Size basis, bool rx, bool ry);
  static bool subgrid_contributions(bool, LayoutInput, std::vector<Contribution>&, bool = false, const struct GapProjection* = nullptr);
  [[nodiscard]] float intrinsic_width(float& minimum);
  [[nodiscard]] static bool block_width(const Element&, LayoutInput, float& minimum, float& maximum, bool fit_ratio = false);
  void record_baseline(Contribution& c, const Element& item, bool width) const;
  static LayoutConstraints item_keywords(LayoutInput&, const Element&, const GridTemplate&, Size, Size, struct RatioAxes, Size*);
  bool fit_css_item(LayoutInput&, const Element&, bool, bool, std::optional<Size> = {}, Size* = nullptr, ParentTracks* = nullptr) const;
  [[nodiscard]] LayoutOutput run(LayoutObserver* observer = nullptr);
  [[nodiscard]] GridLayout snapshot(GridLayoutHost host = GridLayoutHost::normal);
  static GridLayout snapshot_root(const GridElement&, LayoutInput, GridLayoutHost, struct FragmentSources* = nullptr);
 private:
  const GridElement& root_;
  const GridTemplate& t_;
  LayoutInput input_;
  Style style_;
  Spec spec_;
  Plan plan_;
  Axis columns_, rows_;
  StackBox box_;
  std::optional<Size> lane_reach_, in_flow_extent_;
  GridLayoutHost host_ = GridLayoutHost::normal;
  bool horizontal_;
  ProbeCache probes_;
  GridLayout* capture_ = nullptr;
  FragmentSources* flow_ = nullptr;
  const Layout* baseline_root_[2] = {this, this};
  std::map<const Element*, std::optional<float>> shifts_[2];
  std::vector<Contribution> dependent_baselines_[2];
  void resolve_baseline_space(Contribution& c, bool width, const Axis* probe = nullptr) const;
  void classify_baseline_limits(std::span<Contribution> items, bool width) const;
  float apply_baseline_padding(const Element& item, Size area, ParentTracks& parent) const;
  [[nodiscard]] ParentTracks parent_for(const Item& item) const;
  [[nodiscard]] Rect cell(const Item& item) const;
  [[nodiscard]] Size scroll_size(bool in_flow_only = false) const;
  bool fit_projection(bool width, bool estimate);
  void measure(bool width, bool feedback = false);
  void size_tracks(std::optional<bool> intrinsic_width = {});
  bool run_lane_element(bool intrinsic);
  [[nodiscard]] float intrinsic_extent(const Axis& axis);
  void resolve_intrinsic_repeats();
  [[nodiscard]] bool needs_baselines(bool width) const;
  [[nodiscard]] std::optional<float> container_baseline(bool last) const;
  void export_groups(const ParentTracks& parent) const;
  [[nodiscard]] std::optional<float> item_baseline(const Element*, Size, bool last, bool width) const;
  [[nodiscard]] float synthesize_baseline(const Element*, Size, bool width) const;
  void align_baselines(std::span<Contribution> items, bool width);
  void resolve_baselines();
  [[nodiscard]] std::optional<float> baseline_shift(const Element* element, bool width) const;
  [[nodiscard]] float aligned_offset(const Element& item, bool width, GridAlign align, float extra) const;
  void finish(Item& item);
  void position_out_of_flow(const GridLaneLayout* lanes = nullptr);
  void position_in_item(const StyledElement& item);
  void position_absolute(Element&, struct StaticAnchor, std::optional<Rect> = {});
};
} // namespace cgpui::grid_detail
