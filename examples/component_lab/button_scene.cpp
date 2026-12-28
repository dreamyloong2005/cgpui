#include "button_scene.hpp"

#include "cgpui/prelude.hpp"

namespace lab {
using namespace cgpui;

bool ButtonScene::active() const { return active_; }

AnyElement ButtonScene::render(ViewContext& context) {
  if (!installed_) {
    context.register_action("toggle", [this](const ViewContext& cx) {
      active_ = !active_;
      cx.request_render();
      return EventResult::consumed_event();
    });
    installed_ = true;
  }
  return button("toggle")
      .key("toggle")
      .label(active_ ? "Enabled" : "Enable")
      .style(Style{}.with_padding(edges(14))
                 .with_border_radius(BorderRadii::all(8))
                 .with_foreground_color(rgb(255, 255, 255))
                 .with_background_color(active_ ? rgb(11, 114, 96) : rgb(42, 87, 186)))
      .build();
}

void ButtonScene::paint(PaintList&, Size) {}
} // namespace lab
