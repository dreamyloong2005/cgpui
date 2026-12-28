#include "element_grid_fragment_position_internal.hpp"
#include "element_grid_fragment_tracks_internal.hpp"
#include "element_grid_fragment_host_internal.hpp"
#include "element_grid_breaks_internal.hpp"
#include "element_grid_page_sequence_internal.hpp"
#include "element_grid_layout_internal.hpp"
#include <algorithm>
#include <cmath>

namespace cgpui {
static Error invalid(const char* reason) { return {ErrorCode::invalid_argument, reason}; }

Result<GridFragmentFlow> layout_grid_fragment_flow(
    const GridElement& root, LayoutInput input, GridFragmentContext context) {
  const auto& style = root.grid_template();
  const float extent = context.page_extent, remaining = context.first_extent.value_or(extent);
  if (!(extent > 0 && remaining >= 0 && remaining <= extent) || !std::isfinite(extent) ||
      style.lanes || input.parent_tracks || context.clip_extent.value_or(0) < 0 ||
      !std::isfinite(context.clip_extent.value_or(0)))
    return std::unexpected(invalid("Invalid Grid fragment context"));
  const bool columns = context.columns_axis;
  const float page = std::max(1.0F, extent);
  const bool width = columns == (style.writing_mode == GridWritingMode::horizontal_tb);
  grid_detail::FragmentSources sources{columns};
  sources.host = context.host;
  GridFragmentFlow flow;
  auto& layout = flow.continuous;
  layout = grid_detail::Layout::snapshot_root(root, input, GridLayoutHost::normal, &sources);
  grid_detail::FragmentAxis axis{width, style.axis_reversed(columns), page, context.host,
                                grid_detail::resolve_sequence(context.sequence, layout)};
  const grid_detail::FragmentHost host{root, layout, context, axis};
  grid_detail::FragmentWriter writer{flow};
  writer.external_unfragmented = context.external_unfragmented;
  writer.root_started = host.before > 0;
  const auto end = axis.paginate(root, sources, layout, host.position, writer);
  if (!end) return std::unexpected(end.error());
  if (auto ok = host.finish(axis, *end, writer); !ok) return std::unexpected(ok.error());
  return flow;
}

Result<double> grid_detail::FragmentAxis::paginate_tracks(const GridElement& root, const FragmentSources& sources,
    const GridLayout& layout, double cursor, FragmentWriter& writer,
    std::span<const std::size_t> earliest, FragmentViewport& viewport) const {
  const auto& tracks = sources.columns ? layout.columns : layout.rows;
  auto by_track = collect_fragment_items(root, sources);
  if (!by_track) return std::unexpected(by_track.error());
  auto axis = *this;
  axis.stop = viewport.ceiling(*this);
  if (layout.monolithic)
    return paginate_monolithic(axis, root, layout, sources, *by_track, cursor, writer);
  const auto points = layout.break_points(host, sources.columns);
  const PageSides sides(sequence, layout, sources.columns, host);
  FragmentTrackPlan plan{tracks, sources.offsets, points, page, extent(layout.content),
                         avoid_inside(layout.container_breaks, host)};
  if (!plan.valid() || tracks.sizes.size() != sources.growable.size())
    return std::unexpected(invalid("Invalid Grid fragmentation tracks"));
  plan.prepare_prefixes(root, *by_track, *this);
  FragmentSpans spans{tracks, points};
  spans.prepare_columns(axis, root, *by_track);
  for (std::size_t i = 0; i < tracks.sizes.size(); ++i) {
    const bool started = writer.path.empty() && writer.root_started;
    const auto start = plan.start(i, cursor, axis.fragment_start, axis.stop,
                                  splittable_track(root, (*by_track)[i], host, i, sources.growable[i], started));
    if (!i && !sources.offsets.front()) viewport.deferred = start.position - cursor;
    axis.stop = viewport.ceiling(*this);
    cursor = earliest.empty() ? start.position : std::max(start.position, earliest[i] * static_cast<double>(page));
    if (start.cut && cursor < axis.stop) {
      if (!(cursor >= 0 && cursor / page < 65536)) return std::unexpected(invalid("Invalid Grid page"));
      const auto next = static_cast<std::size_t>(cursor / page);
      if (sides.destination(i, next) != next) {
        spans.blank_before.push_back(i);
        cursor += page;
        if (cursor < axis.stop && next >= 65535) return std::unexpected(invalid("Too many fragmentainers"));
      }
      spans.cuts.push_back(i);
      // The following track may be empty and have no item slices.
      writer.flow.page_count = std::max(writer.flow.page_count, static_cast<std::size_t>(cursor / page) + 1);
    }
    if (std::min(cursor + tracks.sizes[i], axis.stop) / page > 65536)
      return std::unexpected(invalid("Too many fragmentainers"));
    if (start.cut || start.fresh || cursor > start.position) axis.fragment_start = cursor;
    if (!i) spans.first_fragment = axis.fragment_start;
    spans.starts.push_back(cursor);
    // Fixed-track overflow runs in parallel (Break §2.1).
    auto placed = place_track(axis, root, (*by_track)[i], spans, writer, sources.growable[i]);
    if (!placed) return std::unexpected(placed.error());
    const double end = *placed;
    writer.overflow = std::max(writer.overflow, end);
    cursor = sources.growable[i] || spans.overflows_column() ? end : advance(cursor, tracks.sizes[i]);
    if (!sources.anchors.empty()) viewport.tracks.emplace_back(spans.starts.back(), cursor);
  }
  cursor = plan.finish(cursor, spans.starts.empty() ? cursor : spans.starts.front());
  if (std::min(cursor, axis.stop) / page > 65536) return std::unexpected(invalid("Too many fragmentainers"));
  writer.overflow = std::max(writer.overflow, cursor);
  return cursor;
}

} // namespace cgpui
