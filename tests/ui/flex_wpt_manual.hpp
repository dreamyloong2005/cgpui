#pragma once

#include "flex_wpt_manual_timeline.hpp"
#include "flex_wpt_manual_ink.hpp"
#include "flex_wpt_manual_page.hpp"

namespace flex_wpt {

inline std::string manual_query(std::string_view request) {
  using namespace cgpui;
  std::istringstream in{std::string(request)};
  if ((in >> std::ws).peek() == 'p') return manual_detail::page(in);
  int target, duration;
  std::string prop, end, start;
  if (!(in >> target >> duration >> prop >> start >> end) || duration < 1 || duration > 10000)
    throw std::runtime_error("bad manual timeline");
  const bool alternate = prop == "height";
  const auto initial = css_detail::decode(start);
  const auto final = css_detail::decode(end);
  const auto input = parent_constraints(in);
  const auto pos = in.tellg();
  std::vector<Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  in.seekg(pos);
  const auto labels = manual_detail::decorate(in, nodes);
  if (target < 1 || target >= static_cast<int>(nodes.size()) || nodes.size() > 20)
    throw std::runtime_error("bad manual target");
  auto& node = dynamic_cast<StyledElement&>(*nodes[target]);
  const auto base = node.style();
  const auto tracks = alternate ? std::vector<manual_detail::Track>{} : manual_detail::tracks(initial, prop, final);
  for (std::size_t i = 0; i < nodes.size(); ++i) nodes[i]->assign_id({i + 1});
  std::ostringstream out;
  out << std::setprecision(9);
  auto frame = [&](int t, double progress, const std::string& value) {
    (void)tree->layout(input);
    PaintList paint;
    tree->paint(paint);
    for (const auto& label : labels) row_ink::draw(paint, *label.item, label.box, label.color);
    out << t << ' ' << progress << ' ' << value << ' ' << dump_bounds(nodes) << "| ";
    visual_detail::stream(out, paint);
    out << '\n';
  };
  if (!alternate) {
    frame(-1, 0, "before");
    if (!tree->hit_test({2, 2}).value) throw std::runtime_error("outside hover panel");
  }
  int t, last = -1;
  const int limit = alternate ? 2 * duration : duration;
  while (in >> t) {
    if (t <= last || t > limit) throw std::runtime_error("invalid sample time");
    last = t;
    const auto progress = manual_detail::ease(double(t > duration ? limit-t : t) / duration);
    if (alternate) {
      auto style = base;
      const auto height = std::lerp(base.preferred_size.height, std::stof(final), static_cast<float>(progress));
      style.preferred_size.height = height;
      node.set_box_style(style);
      frame(t, progress, std::to_string(height));
    } else {
      const auto css = manual_detail::sample(tracks, progress);
      node.set_flex_item(css_detail::checked(parse_flex_item(initial + ";" + css)));
      frame(t, progress, css);
    }
  }
  if (!in.eof() || last != limit) throw std::runtime_error("incomplete manual timeline");
  if (!alternate) {
    const auto size = tree->layout_bounds().value().size;
    if (tree->hit_test({size.width + 1, size.height + 1}).value)
      throw std::runtime_error("hover did not exit");
    node.set_flex_item(css_detail::checked(parse_flex_item(initial)));
    frame(limit + 1, 0, "leave");
  }
  return out.str();
}

} // namespace flex_wpt
