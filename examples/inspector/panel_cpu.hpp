#pragma once

#include <optional>
#include <string>
#include <utility>

namespace inspector {
struct Presented;

[[nodiscard]] std::string cpu(std::optional<double> ms);
[[nodiscard]] std::pair<std::string, std::string> cpu_lines(const Presented& frame);
[[nodiscard]] std::pair<std::string, std::string> ui_lines(const Presented& frame);

} // namespace inspector
