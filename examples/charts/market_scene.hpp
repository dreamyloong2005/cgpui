#pragma once

#include "cgpui/charts/chart.hpp"
#include "cgpui/ui/view.hpp"

#include <array>

namespace lab::charts {

class MarketScene final : public cgpui::View {
 public:
  MarketScene();
  cgpui::AnyElement render(cgpui::ViewContext& cx) override;
  void paint(cgpui::PaintList& list, cgpui::Size viewport) override;
  cgpui::EventResult handle_event(const cgpui::PlatformEvent& event,
                                  const cgpui::ViewContext& cx) override;
  void advance();

  cgpui::charts::Market prices;
  cgpui::charts::Chart detail{{0x43484732}}, overview{{0x43484733}};
  bool ready = false, playing = false, ohlc = false;

 private:
  cgpui::WorkbenchTheme theme_;
  std::array<std::array<std::string, 5>, 5> rows_;
  bool first_ = true;
  std::optional<std::size_t> row_;
  std::size_t selected_ = 0;
};

} // namespace lab::charts
