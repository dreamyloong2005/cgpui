#pragma once

#include <string>

namespace cgpui { enum class DispatchInvalidation; }

namespace inspector {
struct Dispatch;
struct HandlerReturn;

struct DispatchLines {
  const char* title;
  std::string first, second;
};

[[nodiscard]] const char* invalidation_label(cgpui::DispatchInvalidation kind);
[[nodiscard]] DispatchLines dispatch_lines(const Dispatch& event);
[[nodiscard]] DispatchLines dispatch_lines(const HandlerReturn& handler);

} // namespace inspector
