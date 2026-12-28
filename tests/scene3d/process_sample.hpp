#pragma once

#include <string_view>

namespace lab::scene3d::probe {

// A point sample of the entire process, not a measure of GPU residency.
bool print_process_sample(std::string_view stage, unsigned cycle);

} // namespace lab::scene3d::probe
