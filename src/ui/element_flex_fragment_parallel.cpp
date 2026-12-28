#include "element_flex_fragment_envelope_internal.hpp"

#include "cgpui/ui/element_layout_nodes.hpp"
#include "element_flex_layers_internal.hpp"
#include "element_flex_clip_internal.hpp"
#include "element_layer_ordering.hpp"
#include "ui_paint_internal.hpp"

#include <unordered_map>

namespace cgpui::flex_detail {

void paint_parallel(const FlexElement& root, PaintList& list, const FragmentPage& page,
                    const FlexFragmentFlow& flow, std::size_t index) {
  const auto bounds = *root.layout_bounds();
  const auto [offset, size, total] = fragment_envelope(page, flow, page.length(bounds), index);
  if (!(size > 0)) return;
  const auto joined = page.slice(bounds, 0, total);
  const auto shared = page.slice(joined, offset, size);
  const auto& style = root.box_style();
  page.push(list, shared);
  list.push_metadata(paint_metadata_for_style(style));
  paint_styled_box_base(list, joined, style);
  list.pop_metadata();
  page.pop(list);

  // Traverse in stacking order across all columns. Promoted descendants
  // keep the slice of the flex item they were collected from.
  const Layers layers(root, grid_detail::Traversal::paint);
  std::unordered_map<const Element*, const FlexFragmentRun*> owners;
  for (const auto& run : flow.runs) for (const auto i : run.children) {
    const auto* item = root.children()[i].get();
    owners.emplace(item, &run);
    for (const auto* layer : layers.after(&root, item)) owners.emplace(layer, &run);
  }
  for (const auto* child : paint_ordered_children(root.children(), &root)) {
    Rect source = shared;
    Rect border = bounds;
    auto target = page;
    const FlexFragmentRun* nested = nullptr;
    if (const auto it = owners.find(child); it != owners.end()) {
      const auto& run = *it->second;
      if (index < run.first_page) continue;
      const auto i = index-run.first_page;
      if (i >= run.fragments.size() || !(page.length(run.fragments[i].clip) > 0)) continue;
      source = run.fragments[i].clip;
      if (run.nested && i >= run.nested->page_count) continue; // Only the outer end decoration remains.
      if (run.nested && child == root.children()[run.children.front()].get()) {
        nested = &run;
        // This run's source includes the joined lengths of its inner pages.
        // Map the fragmented border box back into this run's coordinates.
        const auto start = offset + (i ? 0 : run.first_offset);
        border = page.slice(bounds, run.fragments[i].block_offset - start, total);
      }
      if (!i && run.first_offset > 0)
        target.area = page.slice(page.area, run.first_offset, page.length(page.area)-run.first_offset);
    }
    target.push(list, source);
    list.push_metadata(paint_metadata_for_style(style));
    if (style.overflow == Overflow::hidden)
      list.push_clip(BlockClip::descendants(style, border, root.flex_item().scrollbar_gutters));
    if (nested) {
      const auto part = index - nested->first_page;
      const auto local = target.inside(source, part ? 0 : nested->nested_inset);
      paint_parallel(static_cast<const FlexElement&>(*child), list, local, *nested->nested, part);
    } else child->paint(list);
    if (style.overflow == Overflow::hidden) list.pop_clip();
    list.pop_metadata();
    target.pop(list);
  }
}

} // namespace cgpui::flex_detail
