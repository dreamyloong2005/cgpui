#pragma once

#include "block_range_probe.hpp"
#include "code_probe.hpp"
#include "destination_probe.hpp"
#include "fence_edit_probe.hpp"
#include "heading_probe.hpp"
#include "inline_edit_probe.hpp"
#include "inline_lines_probe.hpp"
#include "label_probe.hpp"
#include "list_probe.hpp"
#include "search_probe.hpp"
#include "table_format_probe.hpp"
#include "table_geometry_probe.hpp"
#include "table_probe.hpp"
#include "table_range_probe.hpp"
#include "visible_break_probe.hpp"
#include "visible_edit_probe.hpp"
#include "visible_lines_probe.hpp"
#include "visible_merge_probe.hpp"
#include "wide_probe.hpp"

namespace markdown_probe {
// Never clear history before a round trip restores every byte, including line endings.
struct Sequence {
  ListProbe list;
  BlockRangeProbe blocks;
  HeadingProbe heading;
  InlineEditProbe inline_edit;
  InlineLinesProbe inline_lines;
  VisibleEditProbe visible;
  VisibleBreakProbe split;
  VisibleLinesProbe lines;
  VisibleMergeProbe merge;
  FenceEditProbe fence;
  DestinationProbe destination;
  LabelProbe label;
  WideProbe wide;
  TableProbe table;
  TableRangeProbe range;
  TableFormatProbe format;
  TableGeometryProbe geometry;
  CodeProbe code;
  SearchProbe search;
  std::string_view phase;
  bool begin(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
             const cgpui::FrameSample& frame) {
    phase = "list";
    return list.begin(scene, cx, frame);
  }
  template<class Reset>
  bool step(lab::markdown::Scene& scene, const cgpui::ViewContext& cx, const cgpui::FrameSample& frame,
            const cgpui::NodeSample& source, const cgpui::NodeSample& preview, std::string_view original,
            cgpui::FrameObserver& observer, Reset clean) {
    const auto next = [&](std::string_view name, auto& suite, auto&... args) {
      phase = name;
      return clean() && suite.begin(scene, cx, frame, args...);
    };
    const auto advance = [&](auto& current, std::string_view name, auto& following, auto&... args) {
      return current.observe(scene, cx, frame, source, preview, original) &&
             (!current.complete() || next(name, following, args...));
    };
    if (phase == "list") return advance(list, "blocks", blocks);
    if (phase == "blocks") return advance(blocks, "heading", heading, observer);
    if (phase == "heading") return advance(heading, "inline_edit", inline_edit, observer);
    if (phase == "inline_edit") return advance(inline_edit, "inline_lines", inline_lines);
    if (phase == "inline_lines") return advance(inline_lines, "visible", visible);
    if (phase == "visible") return advance(visible, "split", split);
    if (phase == "split") return advance(split, "lines", lines);
    if (phase == "lines") return advance(lines, "merge", merge);
    if (phase == "merge") return advance(merge, "fence", fence);
    if (phase == "fence") return advance(fence, "destination", destination);
    if (phase == "destination") return advance(destination, "label", label);
    if (phase == "label") return advance(label, "wide", wide);
    if (phase == "wide") return advance(wide, "table", table);
    if (phase == "table") return advance(table, "range", range, observer);
    if (phase == "range") return advance(range, "format", format, observer);
    if (phase == "format") return advance(format, "alignment", geometry, observer);
    if (phase == "alignment") return advance(geometry, "code", code, observer);
    if (phase == "code") {
      if (!code.observe(scene, cx, frame, source, preview)) return false;
      return !code.complete() || next("search", search);
    }
    if (phase != "search" || !search.observe(scene, cx, frame, source, preview, original)) return false;
    if (!search.complete()) return true;
    phase = {};
    return clean();
  }
};
} // namespace markdown_probe
