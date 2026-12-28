#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace lab::scene3d::probe {

// Optional DXGI observation for this process. No device selection or GPU wait.
bool print_video_memory(std::string_view stage, unsigned cycle,
                        std::optional<std::uint64_t> adapter_luid);

} // namespace lab::scene3d::probe
