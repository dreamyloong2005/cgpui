#include "link_prompt.hpp"

#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>
#include <string_view>

namespace lab::pdf {
using namespace cgpui;

void LinkPrompt::layout(cgpui::pdf::Reader& reader, WidgetTreeBuilder& builder,
                        const ViewContext& cx, const WorkbenchTheme& theme) {
  if (!active()) return;
  const auto s = reader.status();
  if (!current(s, cx)) return dismiss(reader);
  painted_ = false;
  const auto [w, h] = cx.viewport_size;
  if (w != viewport_.size.width || h != viewport_.size.height) pressed_ = Press::none;
  viewport_ = {{}, {w, h}};
  const float width = std::min(720.0F, w - 32);
  const float x = (w - width) / 2;
  const bool picking = mode_ == Mode::picking;
  const float y = picking ? 10 : (h - 162) / 2;
  panel_ = {{x, y}, {width, picking ? 52.0F : 162.0F}};
  heading_ = {{x + 16, y + (picking ? 15 : 19)}, {width - (picking ? 118 : 32), 24}};
  address_ = {{x + 16, y + 55}, {width - 32, 28}};
  cancel_ = picking ? Rect{{x + width - 92, y + 9}, {84, 34}}
                    : Rect{{x + width - 112, y + 109}, {96, 36}};
  open_ = {{x + width - 234, y + 109}, {112, 36}};

  const auto url = reader.pending_link();
  if (pressed_ == Press::open && url_ != url) pressed_ = Press::none;
  url_.clear();
  if (picking) status_ = "Click a link on the page";
  else if (mode_ == Mode::failed) status_ = "Could not open link";
  else if (mode_ == Mode::missed) status_ = "No link here";
  else {
    using enum cgpui::pdf::LinkPhase;
    switch (s.links.phase) {
      case checking: status_ = "Checking link…"; break;
      case no_link: status_ = "No link here"; break;
      case blocked: status_ = "Link blocked"; break;
      case confirm: {
        // Never offer Open for a truncated URL, including after resize.
        const auto size = measure_text(url, theme.font, 14, cx.scale).logical_size;
        if (!url.empty() && size.width > 0 && size.height > 0 &&
            size.width + 4 <= address_.size.width && size.height <= address_.size.height) {
          status_ = "Open external link?";
          url_.assign(url);
        } else status_ = "Cannot display the full URL";
        break;
      }
      default: status_ = "Could not read link"; break;
    }
  }
  const auto layer = builder.add(builder.root(), WidgetNode{.bounds = viewport_, .hit_testable = true,
      .z_order = 1, .cursor = picking ? CursorShape::crosshair : CursorShape::default_arrow});
  builder.add(layer, WidgetNode{.role = AccessibilityRole::label, .name = "PDF link status",
                               .value = status_, .bounds = heading_});
  if (!url_.empty()) {
    builder.add(layer, WidgetNode{.role = AccessibilityRole::label, .name = "PDF link URL",
                                 .value = url_, .bounds = address_});
    builder.add(layer, WidgetNode{.role = AccessibilityRole::button, .name = "Open link",
        .bounds = open_, .hit_testable = true, .cursor = CursorShape::pointing_hand});
  }
  builder.add(layer, WidgetNode{.role = AccessibilityRole::button, .name = "Cancel",
      .bounds = cancel_, .hit_testable = true, .cursor = CursorShape::pointing_hand});
}

void LinkPrompt::paint(PaintList& list, const WorkbenchTheme& t) {
  if (!active()) return;
  const bool picking = mode_ == Mode::picking;
  if (!picking) list.fill_rect(viewport_, {0, 0, 0, 0.32F});
  list.fill_stroked_rounded_rect(panel_, t.surface, BorderRadii::all(12), t.border, 1);
  list.fill_text(heading_, t.text, status_, t.font, picking ? 13 : 16);
  const auto button = [&](Rect rect, std::string_view text, bool primary) {
    list.fill_rounded_rect(rect, primary ? t.accent : t.surface_alt, BorderRadii::all(6));
    list.fill_text({{rect.origin.x + 10, rect.origin.y + 8}, {rect.size.width - 14, 21}},
                   primary ? t.accent_text : t.text, text, t.font, 13);
  };
  button(cancel_, picking ? "Esc" : "Esc  Cancel", false);
  painted_ = true;
  if (!url_.empty()) {
    list.fill_text(address_, t.text, url_, t.font, 14);
    const auto& line = list.commands().back().text;
    painted_ = !line.glyphs.empty() && line.lines.size() == 1 &&
               !line.lines.front().byte_start && line.lines.front().byte_end == url_.size();
    if (painted_) button(open_, "O   Open link", true);
  } else if (!picking) {
    list.fill_text(address_, t.text_muted, "No external link has been opened.", t.font, 13);
  }
}

} // namespace lab::pdf
