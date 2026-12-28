#include "panel.hpp"

#include <algorithm>

namespace inspector {
using namespace cgpui;

const GridSample* Panel::grid_sample(NodeHandle node) const {
  if (!frame_ || frame_->key != node.frame) return nullptr;
  const auto it = std::ranges::find(frame_->grids, node.index, &GridSample::node);
  return it == frame_->grids.end() ? nullptr : &*it;
}

const FlexSample* Panel::flex_sample(NodeHandle node) const {
  if (!frame_ || frame_->key != node.frame) return nullptr;
  const auto it = std::ranges::find(frame_->flexes, node.index, &FlexSample::node);
  return it == frame_->flexes.end() ? nullptr : &*it;
}

bool Panel::layout_node(NodeHandle node) const {
  return session_.grid_mode ? grid_sample(node) != nullptr : flex_sample(node) != nullptr;
}

void Panel::reset_command() {
  command_ = 0;
  flex_focus_ = FlexFocus::slot;
}

void Panel::filter() {
  reset_command();
  method_ = query_.empty() ? "Tree" : "Key match";
  rows_.clear();
  selected_.reset();
  if (!frame_) return;
  const auto append = [&](const auto& samples) {
    for (const auto& sample : samples)
      if (query_.empty() || devtools::display_path(*frame_, sample.node).contains(query_))
        rows_.push_back({frame_->key, sample.node});
  };
  if (session_.grid_mode) append(frame_->grids);
  else if (session_.flex_mode) append(frame_->flexes);
  else rows_ = devtools::search_keys(*frame_, query_);
  if (!rows_.empty()) selected_ = rows_.front();
}

void Panel::select_parent() {
  if (!frame_ || !selected_) return;
  auto parent = devtools::parent(*frame_, *selected_);
  while (session_.layout_mode() && parent && !layout_node(*parent))
    parent = devtools::parent(*frame_, *parent);
  if (parent) {
    query_.clear();
    filter();
    selected_ = parent;
    method_ = "Parent";
  }
}

void Panel::click(Point point, WindowRuntime& runtime) {
  if (session_.editing_enabled && contains(layout::edit, point)) {
    session_.editing = true;
    return;
  }
  if (contains(layout::timeline, point)) return session_.trace_control(TraceControl::open);
  if (contains(layout::refresh, point)) return session_.capture(runtime, false);
  if (contains(layout::change, point)) return session_.capture(runtime, true);
  if (contains(layout::up, point)) return select_parent();
  if (!frame_) return;
  if (contains(layout::rows, point)) {
    auto row = static_cast<std::size_t>((point.y - layout::rows.origin.y) / layout::row_height);
    if (row < rows_.size()) {
      reset_command();
      selected_ = rows_[row];
      method_ = "Tree";
    }
    return;
  }
  const auto logical = preview_.logical_point(point);
  if (!logical) return;
  query_.clear();
  filter();
  if (session_.layout_mode()) {
    // The overlay is not an input surface. Use the displayed frame's geometry
    // even if the application has presented a newer layout since capture.
    method_ = session_.grid_mode ? "Grid bounds" : "Flex bounds";
    selected_.reset();
    for (auto candidate : devtools::bounds_candidates(*frame_, *logical)) {
      if (!layout_node(candidate)) continue;
      selected_ = candidate;
      if (session_.flex_mode) select_flex_item(*logical);
      break;
    }
    return;
  }
  auto pick = devtools::pick(*frame_, *logical, *session_.observer, runtime);
  selected_ = pick.exact;
  method_ = "Live hit";
  if (!selected_ || frame_->nodes[selected_->index].role == AccessibilityRole::generic) {
    if (!pick.geometry.empty()) selected_ = pick.geometry.front();
    method_ = "Bounds candidate";
  }
}
} // namespace inspector
