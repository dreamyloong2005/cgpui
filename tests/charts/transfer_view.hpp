#pragma once

#include "../../examples/charts/scene.hpp"
#include "cgpui/ui/view.hpp"

namespace charts_transfer {

// A transfer workload is not an input test. Do not let an incidental
// pointer-enter add a tooltip to one of the processes in a pair.
class TransferView final : public cgpui::View {
 public:
  explicit TransferView(lab::charts::Scene& scene) : scene_(scene) {}
  unsigned suppressed = 0;

  cgpui::AnyElement render(cgpui::ViewContext& cx) override {
    if (!suppressed) return scene_.render(cx);
    scene_.ready = scene_.chart.layout({});
    return {};
  }

  void paint(cgpui::PaintList& list, cgpui::Size viewport) override {
    if (!suppressed) return scene_.paint(list, viewport);
    list.fill_rect({{}, viewport}, {0, 0, 0, 1});
    scene_.chart.paint(list, cgpui::workbench_theme({}));
  }

 private:
  lab::charts::Scene& scene_;
};

} // namespace charts_transfer
