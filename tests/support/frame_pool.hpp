#pragma once

#if defined(__APPLE__)
#include <functional>
#endif

namespace cgpui_test {

#if defined(__APPLE__)
int with_frame_pool(const std::function<int()>& run);
#else
int with_frame_pool(auto&& run) { return run(); }
#endif

} // namespace cgpui_test
