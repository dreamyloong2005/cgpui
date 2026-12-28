#pragma once

#include "cgpui/core/geometry.hpp"

namespace cgpui {

// A platform may temporarily have no drawable pixels (e.g. iconic Win32).
// Malformed extents and scales are not suspension and must still fail validation.
[[nodiscard]] bool runtime_surface_suspended(Size size, DpiScale scale);

} // namespace cgpui
