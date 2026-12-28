#pragma once
#include "element_grid_model_internal.hpp"
#include <limits>

namespace cgpui::grid_detail {

struct Sizing {
  // Percentages are normalized to pixels or auto for the current pass.
  GridTrack::Kind minimum = GridTrack::Kind::pixels;
  GridTrack::Kind maximum = GridTrack::Kind::pixels;
  float base = 0;
  float limit = 0;
  float flex = 0;
  float cap = std::numeric_limits<float>::infinity();
  bool unbounded = false, infinitely_growable = false;
  bool stretch = false;
  bool collapsed = false;
};

enum class SizingMode { layout, min_content, max_content };
struct Contribution {
  Range range;
  float min_content, max_content;
  float minimum = -1; // Negative means use the automatic minimum (§6.6).
  bool flexible = false;
  const Element* participant = nullptr;
  float baseline_distance = 0;
  bool last_baseline = false;
  float outer_floor = 0; // Non-content edges remain even at zero content size.
  std::optional<float> baseline_inset; // Percentage basis reduction from shared insets.
  bool local_last = false; // Original preference before projecting across reversed axes.
  float synthetic_extent = -1; // Unwrapped length of a size-dependent baseline.
  int candidate_span = 0; // Temporary automatic wrapper span; range.start is local to it.
  float transfer_cap = std::numeric_limits<float>::infinity(); // §6.6 automatic minimum only.
  float baseline_extent = 0; // Before the shim, including projected edges.
  bool content_edge = false, conditional_edge = false;
  std::shared_ptr<const struct BaselineGap> baseline_gaps;
  float subgrid_inset = 0, subgrid_edge = 0; // Signed §9 adjustments pending at the track owner.
};

struct Axis {
  std::vector<GridTrack> tracks;
  std::vector<Sizing> sizing;
  std::vector<float> sizes;
  // Keep cumulative coordinates precise until after subtracting span edges.
  std::vector<double> offsets;
  GridLineNames names;
  float gap, percent, gap_offset;
  GridCalculation gap_calculation;
  float distributed_gap = 0;
  GridDistribution distribution;
  bool definite;
  bool inherited;
  bool intrinsic_block_max = false;
  bool stacking = false;
  std::vector<float> inherited_sizes;
  std::vector<int> indefinite;
  std::vector<Contribution> intrinsic_items;

  Axis(const AxisSpec& spec, const Plan& plan, bool columns);
  [[nodiscard]] bool needs_measurement() const;
  void measure(std::vector<Contribution> contributions);
  [[nodiscard]] float extent() const;
  [[nodiscard]] float min_extent(SizingMode mode = SizingMode::min_content) const;
  void fit(float available);
  [[nodiscard]] float length(Range range) const;
  [[nodiscard]] std::vector<float> snapshot_offsets() const;
  [[nodiscard]] double gutter_size() const;
  void position(double available);
  void position_inherited();
  void resolve_percentages(float available);
};

[[nodiscard]] float breadth(GridTrack::Kind kind, float value,
                            std::optional<float> available, float offset = 0,
                            const GridCalculation& calculation = {});
[[nodiscard]] Sizing initialize(GridTrack track, std::optional<float> available);
[[nodiscard]] float positive(float value);
[[nodiscard]] EdgeSizes layout_insets(const Element& element, const Style& style);
void resolve_edges(EdgeSizes& used, const GridEdgeSizes& css, Size basis, bool allow_signed);
struct PositionInsets { EdgeSizes value; GridEdgeFlags set; };
[[nodiscard]] PositionInsets positioned_insets(const Element& element, Size area);
void resolve_spans(std::span<Sizing> sizing, std::span<const Contribution> items,
                   float gap, SizingMode mode);
void intrinsic_flex(std::span<Sizing> sizing, std::span<const Contribution> items,
                    float gap);
void expand_flex(std::span<const Sizing> sizing, std::span<float> sizes, double room);

} // namespace cgpui::grid_detail
