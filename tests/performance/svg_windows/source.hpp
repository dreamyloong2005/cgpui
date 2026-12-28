#pragma once

#include "cgpui/renderer/renderer_types.hpp"

namespace svg_windows {

using Source = cgpui::ImageAsset (*)(bool alternate);
int run(int argc, char** argv, bool vector, Source source);

} // namespace svg_windows
