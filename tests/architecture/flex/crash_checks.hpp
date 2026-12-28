#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_crash() {
  check_limits({
    {"scripts/dev/flex_wpt_support/crash_controls.py", 120},
    {"tests/ui/flex_wpt_crash_events.hpp", 100},
    {"tests/ui/flex_wpt_crash_gutter.hpp", 55},
    {"scripts/dev/flex_wpt_support/crash_gutters.py", 45},
    {"tests/ui/flex_wpt_crash_inline.hpp", 80},
    {"tests/ci/flex_wpt_crash_controls_test.py", 95},
    {"scripts/dev/flex_wpt_support/crash_document.py", 90},
    {"scripts/dev/flex_wpt_support/crash_edit.py", 90},
    {"scripts/dev/flex_wpt_support/crash_frames.py", 65},
    {"scripts/dev/flex_wpt_support/crash_media.py", 40},
    {"tests/ui/flex_wpt_crash_media.hpp", 75},
    {"tests/ui/flex_wpt_crash_document.hpp", 30},
    {"tests/ui/flex_wpt_crash_frames.hpp", 100},
    {"tests/ui/flex_wpt_crash_edit.hpp", 80},
    {"tests/ui/flex_wpt_crash_format.hpp", 125},
    {"tests/ci/flex_wpt_crash_document_test.py", 100},
    {"scripts/dev/flex_wpt_support/crash_fragmented.py", 80},
    {"tests/ci/flex_wpt_crash_fragmented_test.py", 75},
    {"tests/ui/flex_wpt_crash_anonymous.hpp", 95},
    {"tests/ui/flex_wpt_crash_columns.hpp", 105},
    {"tests/ui/flex_wpt_crash_fragmented.hpp", 65},
    {"tests/ui/flex_fragment_anonymous.hpp", 55},
    {"src/ui/element_flex_fragment_extent_internal.hpp", 25},
    {"src/ui/element_flex_fragment_extent.cpp", 75},
  });
  const auto runner = read("tests/ui/flex_wpt_crash.hpp");
  const auto events = read("tests/ui/flex_wpt_crash_events.hpp");
  const auto spans = read("tests/ui/flex_wpt_crash_inline.hpp");
  const auto frames = read("tests/ui/flex_wpt_crash_frames.hpp");
  const auto edit = read("tests/ui/flex_wpt_crash_edit.hpp");
  const auto format = read("tests/ui/flex_wpt_crash_format.hpp");
  const auto media = read("tests/ui/flex_wpt_crash_media.hpp");
  const auto columns = read("tests/ui/flex_wpt_crash_columns.hpp");
  const auto anonymous = read("tests/ui/flex_wpt_crash_anonymous.hpp");
  const auto fragmented = read("tests/ui/flex_wpt_crash_fragmented.hpp");
  require(has(fragmented, "parse_flex_style(style)") && has(fragmented, "css.legacy_box") &&
              has(fragmented, "flow.reflect(old,") && has(columns, "flex_fragments(pre,") &&
              has(columns, "pre.paint(list)") && has(columns, "first == 0") &&
              has(anonymous, "wrap_text_measurement(") && has(anonymous, "std::make_unique<ImageElement>") &&
              has(anonymous, "children().erase(") && has(anonymous, "children().insert(") &&
              has(read("src/ui/element_flex_fragments.cpp"), "flex_detail::fragment_extent(") &&
              has(read("tests/ui/flex_fragment_test.cpp"), "flex_fragment_checks::anonymous()"),
          "reconstruct the real image inside a retained, fragmented anonymous legacy item");
  require(has(media, "with_intrinsic_size(fallback)") && has(media, "set_position(Position::fixed)") &&
              has(media, "set_position(Position::absolute)") && has(media, "document.layout(input)") &&
              !has(media, "FixedSizeElement"), "media needs a native positioned replaced object");
  require(has(runner, "crash_detail::document(") && has(frames, "root.append_child(") &&
              has(frames, "blank.layout(input)") && has(edit, "text.insert_text(replacement)") &&
              has(format, "flex_->remove_child(") && has(format, "model_.selected_text()"),
          "execute document and frame mutations on native retained trees");
  require(has(runner, "program.events.move.append_to_same_parent()") && has(runner, "program.events.check()") &&
              has(spans, "children.erase(children.begin())") && has(spans, "children.push_back(std::move(span))"),
          "orthogonal inline reordering must preserve the original span through two layouts");
  require(has(events, "flex_scroll_metrics(*scroller)") && has(events, "state.can_scroll_x()") &&
              has(events, "Position::absolute") && has(runner, "flex_control(b, std::move(flex))") &&
              has(events, "dynamic_cast<cgpui::ButtonElement&>"),
          "crash controls must exercise native scrolling and buttons");
}

} // namespace framework_checks
