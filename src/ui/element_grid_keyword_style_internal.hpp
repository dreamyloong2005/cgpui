#pragma once

#include "cgpui/ui/element_style_nodes.hpp"

#include <memory>
#include <utility>

namespace cgpui::grid_detail {

// Probe a copy so a throwing intrinsic measurement restores the original
// grid box. Successful probes keep the resolved constraints for this pass.
class KeywordStyle {
 public:
  KeywordStyle(std::unique_ptr<Style>* target, const StyledElement* box) : target_(target) {
    if (target) saved_ = std::exchange(*target, std::make_unique<Style>(box->style()));
  }
  ~KeywordStyle() { if (target_) *target_ = std::move(saved_); }
  void commit() { target_ = nullptr; }

 private:
  std::unique_ptr<Style>* target_;
  std::unique_ptr<Style> saved_;
};

} // namespace cgpui::grid_detail
