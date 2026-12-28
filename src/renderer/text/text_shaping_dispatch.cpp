#include "text_shaping_internal.hpp"

#include "text_shape_cache_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui {
namespace {

bool request_uses_test_fonts(const TextShapingRequest& request) {
  return std::ranges::any_of(
      request.font_fallback_faces,
      [](const FontFaceDescriptor& face) {
        return face.source == FontSource::test;
      });
}

TextShapeRun shape_text_natively(TextShapingRequest request) {
  if (request.backend.used == TextShapingBackend::directwrite) {
    return shape_text_with_directwrite(std::move(request));
  }
  if (request.backend.used == TextShapingBackend::harfbuzz) {
    return shape_text_with_harfbuzz(std::move(request));
  }
#if defined(__APPLE__)
  // text_shaping_coretext_macos.cpp is compiled on macOS only
  // (packages/renderer/mcpp.toml), and only macOS selects core_text.
  if (request.backend.used == TextShapingBackend::core_text) {
    return shape_text_with_core_text(std::move(request));
  }
#endif
  return shape_text_with_deterministic_fallback(std::move(request));
}

} // namespace

TextShapeRun shape_text_with_selected_backend(TextShapingRequest request) {
  if (request.backend.used == TextShapingBackend::deterministic_fallback) {
    return shape_text_with_deterministic_fallback(std::move(request));
  }
  if (request_uses_test_fonts(request)) {
    request.backend.used = TextShapingBackend::deterministic_fallback;
    request.backend.fallback_reason =
        TextShapingFallbackReason::unsupported_font_source;
    return shape_text_with_deterministic_fallback(std::move(request));
  }
  if (const TextShapeRun* cached = find_cached_text_shape(request);
      cached != nullptr) {
    return *cached;
  }
  return shape_and_cache_native_text(request);
}

TextShapeRun shape_and_cache_native_text(const TextShapingRequest& key) {
  TextShapeRun run = shape_text_natively(key);
  if (run.used_backend != TextShapingBackend::deterministic_fallback) {
    store_cached_text_shape(key, run);
  }
  return run;
}

} // namespace cgpui
