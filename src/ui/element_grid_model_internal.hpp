#pragma once
#include "cgpui/ui/element_grid.hpp"
#include "element_grid_subgrid_export_internal.hpp"
#include "grid_limits_internal.hpp"
#include <memory>
#include <optional>
#include <span>
#include <vector>
namespace cgpui::grid_detail {
constexpr int unplaced = -axis_limit - 1;

struct Range {
  int start = unplaced;
  int span = 1;
  [[nodiscard]] bool definite() const { return start != unplaced; }
  [[nodiscard]] int end() const { return start + span; }
};

struct Item {
  Element* element;
  Range columns, rows;
  Size measured;
  bool reusable_height = false;
  float flow_block_origin = 0; // Aligned, before relative or sticky positioning.
  float flow_inline_origin = 0;
  std::unique_ptr<SharedLines> shared;
};

struct Plan {
  int columns = 0, rows = 0;
  int before_columns = 0, before_rows = 0;
  std::vector<Item> items;
};

struct AxisSpec {
  std::vector<GridTrack> tracks;
  std::vector<bool> auto_fit;
  GridLineNames names;
  std::vector<float> inherited_sizes;
  std::vector<std::optional<float>> inherited_maxima; // §6.6: null for non-fixed maxima.
  float inherited_fixed_gap = 0;
  std::vector<int> indefinite; // Prefix count for inherited track estimates.
  std::vector<std::size_t> explicit_name_counts;
  std::vector<std::size_t> inherited_name_counts;
  std::span<const GridTrack> implicit;
  int area_tracks = 0; // Tracks sized by grid-auto-* within the explicit grid.
  std::optional<float> available;
  std::optional<float> repeat_min;
  std::optional<float> repeat_max;
  float gap = 0;
  float gap_percent = 0, gap_offset = 0;
  GridCalculation gap_calculation;
  GridDistribution distribution = GridDistribution::stretch;
  bool inherited = false, reversed = false;
  bool automatic_minimum = false, auto_repeat = false;
  std::vector<float> hypothetical_repeat; // Grid Lanes §3.1.1, per pattern entry
  [[nodiscard]] int count() const { return static_cast<int>(tracks.size()); }
};

struct GridArea {
  std::string name;
  Range columns, rows;
};

struct Spec {
  AxisSpec columns, rows;
  GridAutoFlow flow;
  bool horizontal = true, standalone_lane_columns = false;
  GridAlign justify_items = GridAlign::stretch, align_items = GridAlign::stretch;
  std::optional<float> stacking_inline_space, item_inline_space;
  std::vector<GridArea> areas;
};
struct Axis;
struct ParentTracks {
  const GridElement* owner;
  const Axis *columns, *rows;
  Range column_range, row_range;
  const Spec* spec;
  int before_columns, before_rows;
  const Layout* parent_layout;
  GridLayout* snapshot = nullptr;
  struct ProjectionBudget* projection = nullptr;
  std::optional<float> item_inline_space;
  SharedLines* shared = nullptr;
  bool baseline_fallback[2]{}; // Resolved after sizing, indexed by physical width.
  EdgeSizes flex_baseline_padding; // Only the direct Flex item's final layout.
  const Element* subject = nullptr;
  struct WrapperBreaks* wrappers = nullptr;
};
[[nodiscard]] Spec expand(const GridTemplate& tracks, const Style& style,
                          LayoutConstraints constraints, const ParentTracks* parent);
void add_areas(Spec& spec, const std::vector<std::string>& areas);
void repeat_tracks(AxisSpec& axis, std::span<const GridTrack> list,
                   std::span<const GridRepeat> groups);
[[nodiscard]] Range resolve(const GridAxisPlacement& placement, const AxisSpec& axis,
                            const std::string& area, bool absolute = false, std::size_t automatic = 1);
[[nodiscard]] Plan place_items(const Spec& spec, std::span<const AnyElement> children);

} // namespace cgpui::grid_detail
