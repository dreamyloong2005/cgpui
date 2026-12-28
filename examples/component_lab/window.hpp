#pragma once

#include "cgpui/ui/view.hpp"

#include <functional>
#include <string>

namespace lab {
using AfterFrame = std::function<void(const cgpui::ViewContext&)>;
int run(cgpui::View& view, std::string title, AfterFrame after_frame = {});
} // namespace lab
