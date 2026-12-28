#pragma once

#include "text_shaping_internal.hpp"

namespace cgpui {

#if defined(_WIN32)
// User-owned measurement caches can outlive a thread-local collection.
[[nodiscard]] bool dwrite_has_local_collection();
#endif

// Returns the cached run for an identical request on this thread, or null.
// A hit performs no allocation; the pointer is valid until the next store.
[[nodiscard]] const TextShapeRun* find_cached_text_shape(
    const TextShapingRequest& request);

// After a miss for a native request with no test fonts, produce the
// caller's own run even when capacity is zero or native shaping fails.
[[nodiscard]] TextShapeRun shape_and_cache_native_text(const TextShapingRequest& key);

void store_cached_text_shape(
    const TextShapingRequest& request,
    const TextShapeRun& run);

} // namespace cgpui
