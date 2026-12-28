#pragma once

namespace studio_crash {
inline constexpr unsigned probe_exception_code = 0xe0475055u;
bool install_filter() noexcept;
} // namespace studio_crash
