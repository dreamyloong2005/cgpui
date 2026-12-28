#pragma once

#include "cgpui/core/pixel_scale.hpp"
#include "text_cursive_samples.hpp"

#include <functional>
#include <string_view>

namespace cgpui_test {

using CursiveProbe = std::function<bool(CursiveSample, cgpui::DpiScale, bool, std::string_view)>;
bool probe_syriac_supplement(const char* path, const CursiveProbe& probe);
bool verify_dwrite_collection_scope();

} // namespace cgpui_test
