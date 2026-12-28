#pragma once

#include "flex_wpt_crash_anonymous.hpp"
#include "cgpui/ui/flex_fragment.hpp"
#include "cgpui/ui/paint.hpp"

namespace flex_wpt::crash_detail {

// CSS Multi-column §3.4, auto count and normal gap. A zero specified
// column width is valid but the used width is floored to one CSS pixel.
struct Columns {
  float gap, width, height;
  Columns(float available, float specified, float em, float extent) : gap(em), height(extent) {
    const auto count = std::max(1.f, std::floor((available+gap)/(std::max(1.f, specified)+gap)));
    width = std::max(0.f, (available+gap)/count-gap);
  }
};

struct Continuation {
  cgpui::FlexFragment fragment;
  PreformattedRun* owner;
  const cgpui::ImageElement* image;
};

struct ColumnFlow {
  cgpui::FlexElement& pre;
  PreformattedRun& run;
  Columns columns;
  std::vector<Continuation> chain;

  std::size_t reflow(cgpui::LayoutInput input) {
    using namespace cgpui;
    if (pre.children().size() != 1 || pre.children().front().get() != &run)
      throw std::runtime_error("fragmented anonymous parent was removed");
    input.constraints.max_size = {columns.width, columns.height};
    (void)pre.layout(input);
    const auto image = run.image().layout_bounds().value();
    const auto parts = css_detail::checked(flex_fragments(pre, columns.height, columns.height));
    if (parts.size() < 2 || image.size.height != columns.height || image.size.width != 0)
      throw std::runtime_error("missing fragmented image layout");
    std::size_t first = parts.size();
    chain.clear();
    for (const auto& part : parts) {
      const auto& clip = part.clip;
      const bool intersects = image.origin.y < clip.origin.y + clip.size.height &&
                              image.origin.y + image.size.height > clip.origin.y;
      if (intersects) first = std::min(first, chain.size());
      chain.push_back({part, &run, intersects ? &run.image() : nullptr});
    }
    if (first == 0 || first == chain.size() || chain.front().image)
      throw std::runtime_error("image is not a child of an anonymous continuation");
    bool painted = false;
    for (std::size_t i = 0; i < chain.size(); ++i) {
      const auto& slice = chain[i];
      const Point origin{static_cast<float>(i)*(columns.width + columns.gap), 0};
      const Point delta{origin.x, -slice.fragment.clip.origin.y};
      pre.offset_layout(delta);
      PaintList list;
      list.push_clip({origin, slice.fragment.clip.size});
      pre.paint(list);
      list.pop_clip();
      for (const auto& cmd : list.commands())
        if (cmd.kind == PaintCommandKind::image && slice.image && cmd.clip_rect &&
            cmd.image.bounds.size.height == columns.height) painted = true;
      pre.offset_layout({-delta.x, -delta.y});
    }
    if (!painted) throw std::runtime_error("missing clipped image paint");
    return first;
  }

  void reflect(std::size_t index, std::string alt) {
    auto& target = chain.at(index);
    if (!index || !target.image || target.owner != chain.front().owner || target.owner != &run)
      throw std::runtime_error("no previous continuation at image removal");
    // Detach every occurrence before the old frame is destroyed. There is
    // one meaningful child, but its parent also owns preceding fragments.
    const auto* old = target.image;
    for (auto& part : chain) if (part.image == old) part.image = nullptr;
    target.owner->add_alt(std::move(alt), *old);
    if (chain.front().owner != pre.children().front().get())
      throw std::runtime_error("lost the first continuation");
  }
};

} // namespace flex_wpt::crash_detail
