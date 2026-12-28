#pragma once

#include "dx12_native_internal.hpp"
#include <cstdint>

namespace cgpui {
struct Dx12State;
// Reports removal/rebuild only; a live device keeps the caller's original error.
Result<void> dx12_check_frame_removal(Dx12State& state);
Result<void> dx12_prepare_frame(Dx12State& state);
Result<void> dx12_prepare_present(Dx12State& state, std::uint64_t frame_generation);
Result<void> dx12_handle_frame_failure(Dx12State& state, Error error);
Result<void> dx12_resize_recovering(Dx12State& state, Size size, DpiScale scale);
} // namespace cgpui
