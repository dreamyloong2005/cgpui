#pragma once

#include "cgpui/core/geometry.hpp"
#include "cgpui/renderer/renderer_backend_info.hpp"
#include "cgpui/ui/runtime_diagnostics.hpp"

#include <iosfwd>
#include <optional>
#include <string>
#include <string_view>

namespace optical {

[[nodiscard]] bool valid_clock_id(std::string_view id);

class Session {
 public:
  Session(std::string_view clock_id, std::ostream& out);
  [[nodiscard]] bool observe(std::string_view system, const cgpui::RendererBackendInfo& device,
                             cgpui::Size viewport, float scale, const std::optional<cgpui::FrameStatistics>& stats);
  [[nodiscard]] bool finish(int run_status);

 private:
  bool write(std::string_view phase) const;
  std::string clock_id_, system_;
  std::ostream& out_;
  cgpui::RendererBackendInfo device_;
  cgpui::Size viewport_;
  float scale_ = 0;
  int frames_ = 0;
  bool active_;
};

} // namespace optical
