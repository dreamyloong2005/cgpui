#pragma once

#include "cgpui/scene3d/view.hpp"
#include "cgpui/ui/view.hpp"

#include <string_view>

namespace lab::scene3d {

std::vector<cgpui::scene3d::Mesh> intersection(bool reverse);

class Scene final : public cgpui::View {
 public:
  explicit Scene(bool straight = false);
  cgpui::AnyElement render(cgpui::ViewContext& cx) override;
  void paint(cgpui::PaintList& list, cgpui::Size viewport) override;
  cgpui::EventResult handle_event(const cgpui::PlatformEvent& event,
                                  const cgpui::ViewContext& cx) override;

  cgpui::scene3d::SceneView model{{0x47310001}};
  bool ready = false, reversed = false, menu = false;
  bool faded = false, clipped = false, inset = false;
  cgpui::Rect popover{}, options{};

 private:
  static constexpr std::string_view keys = "RVCI";
  static constexpr const char* labels[]{"Reverse order", "Dim scene", "Clip right half", "Inset viewport"};
  void toggle(char key);
  bool initial_ = true;
};

} // namespace lab::scene3d
