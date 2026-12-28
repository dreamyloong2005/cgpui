#pragma once

#include "flex_wpt_fields.hpp"
#include "flex_wpt_controls.hpp"
#include "flex_wpt_anonymous.hpp"
#include "flex_wpt_inline_line.hpp"
#include "flex_wpt_empty_line.hpp"
#include "flex_wpt_forms.hpp"
#include "flex_wpt_flow_root.hpp"

namespace flex_wpt {

inline cgpui::AnyElement read_node(std::istream& input, std::vector<cgpui::Element*>& nodes, int depth,
                                   bool* measure_baseline = nullptr, cgpui::FlexElement* owner = nullptr) {
  using namespace cgpui;
  int count;
  const auto b = read_box(input, nodes.size(), depth, count);
  b.generated.check(owner != nullptr, depth == 0 || b.flex, count);
  if (b.no_box) throw std::runtime_error("missing principal box before mutation");
  if (b.measure_baseline && !measure_baseline) throw std::runtime_error("unsupported baseline control");
  if (measure_baseline) *measure_baseline = b.measure_baseline;
  if (auto label = native_run(b, owner, nodes); label.has_value()) return std::move(*label);
  AnyElement node = form_control(b, count);
  if (node) {
    nodes.push_back(node.get());
  } else if (b.toggle_em) {
    if (count || b.flex || !b.text.values.empty()) throw std::runtime_error("invalid toggle");
    node = toggle_control(b.style, b.toggle_em, b.radio, depth == 0);
    nodes.push_back(node.get());
  } else if (b.form.flow_root) {
    if (depth || !count || (b.form.quirks && count != 1)) throw std::runtime_error("invalid normal-flow root");
    auto host = std::make_unique<DocumentBlock>(b.style.preferred_size.width,
        b.style.preferred_size.height, b.form.quirks);
    auto block = std::make_unique<StyledElement>(b.style);
    nodes.push_back(block.get());
    for (int i = 0; i < count; ++i) block->children().push_back(read_node(input, nodes, depth + 1));
    apply_box(*block, b);
    host->append_flow(std::move(block), b.form.quirks);
    return host;
  } else if ((!depth && !b.measure_text && !b.block_host && !b.grid.container) || b.flex) {
    auto row = std::make_unique<FlexElement>(b.css);
    row->set_box_style(b.style);
    const auto index = nodes.size();
    nodes.push_back(row.get());
    for (int i = 0; i < count; ++i) {
      b.generated.append(*row, i);
      if (auto child = read_node(input, nodes, depth + 1, nullptr, row.get()))
        row->append_child(std::move(child));
    }
    b.generated.append(*row, count);
    node = flex_control(b, std::move(row));
    nodes[index] = node.get();
  } else if (b.empty_line_height) {
    if (count != 1 || !b.text.values.empty()) throw std::runtime_error("invalid line host");
    const auto index = nodes.size();
    nodes.push_back(nullptr);
    auto atom = read_node(input, nodes, depth + 1);
    node = std::make_unique<EmptyLine>(b.style, b.empty_line_height, std::move(atom));
    nodes[index] = node.get();
  } else if (b.inline_em) {
    auto line = std::make_unique<InlineLine>(b.style, b.inline_em);
    nodes.push_back(line.get());
    for (int i = 0; i < count; ++i) line->children().push_back(read_node(input, nodes, depth + 1));
    node = std::move(line);
  } else if (b.table.role) {
    if (!b.text.values.empty() || b.grid.tracks) throw std::runtime_error("unsupported table run");
    auto table = std::make_unique<TableBox>(b.style, b.table);
    nodes.push_back(table.get());
    for (int i = 0; i < count; ++i) table->children().push_back(read_node(input, nodes, depth + 1));
    node = std::move(table);
  } else if (b.grid.tracks) {
    auto grid = std::make_unique<GridElement>(*b.grid.tracks, StyleState{.base=b.style});
    nodes.push_back(grid.get());
    for (int i = 0; i < count; ++i) grid->children().push_back(read_node(input, nodes, depth + 1));
    node = std::move(grid);
  } else if (!b.text.values.empty()) {
    node = std::make_unique<grid_wpt::AhemBox>(measured_text(b.text), b.style);
    nodes.push_back(node.get());
  } else if ((b.image.width > 0 && b.image.height > 0) || b.form.pending_image) {
    if (count) throw std::runtime_error("image has children");
    ImageAssetDescriptor asset;
    asset.id = {1};
    asset.logical_size = b.image;
    node = std::make_unique<ImageElement>(ImageElementKind::image, image_source(asset),
                                          StyleState{.base=b.style});
    nodes.push_back(node.get());
  } else {
    auto block = std::make_unique<StyledElement>(b.style);
    nodes.push_back(block.get());
    for (int i = 0; i < count; ++i) block->children().push_back(read_node(input, nodes, depth + 1));
    node = std::move(block);
  }
  apply_box(*node, b);
  return node;
}

inline cgpui::LayoutInput parent_constraints(std::istream& in) {
  cgpui::LayoutInput input;
  float width, height;
  if (!(in >> width >> height)) throw std::runtime_error("missing parent size");
  if (width >= 0) input.constraints.max_size.width = width;
  if (height >= 0) input.constraints.max_size.height = height;
  return input;
}

inline std::string dump_bounds(const std::vector<cgpui::Element*>& nodes, std::optional<float> baseline = {}) {
  std::ostringstream out;
  out << std::setprecision(9);
  for (const auto* node : nodes) {
    const auto* range = dynamic_cast<const RangeInput*>(node);
    const auto r = range ? range->observed() : node ? node->layout_bounds().value() : cgpui::Rect{};
    out << r.origin.x << ' ' << baseline.value_or(r.origin.y) << ' ' << r.size.width << ' ' << r.size.height << ' ';
  }
  return out.str();
}

inline std::string layout_query(std::string_view request) {
  std::istringstream in{std::string(request)};
  const auto input = parent_constraints(in);
  std::vector<cgpui::Element*> nodes;
  bool baseline = false;
  auto tree = read_node(in, nodes, 0, &baseline);
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra tree fields");
  const auto size = tree->layout(input).size;
  if (baseline) {
    const auto& text = dynamic_cast<const grid_wpt::AhemBox&>(*tree);
    return dump_bounds(nodes, text.grid_baseline(size, input.scale, false, false).value());
  }
  return dump_bounds(nodes);
}

} // namespace flex_wpt
