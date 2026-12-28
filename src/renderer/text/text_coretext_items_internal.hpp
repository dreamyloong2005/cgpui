#pragma once

#include "text_bidi_shaping_internal.hpp"
#include "text_shaping_native_internal.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace cgpui::detail {

// One contiguous input to a CTLine, or one control handled by the builder.
// Each UTF-16 unit maps to a request-relative UTF-8 offset, plus an end sentinel.
struct CoreTextItem {
  std::vector<std::uint16_t> units;
  std::vector<std::size_t> offsets;
  std::optional<TextShapingDirection> direction;
  bool control = false;
};

class CoreTextItems {
 public:
  explicit CoreTextItems(const TextShapingRequest& request);
  [[nodiscard]] bool next(CoreTextItem& item);

 private:
  std::string_view text_;
  std::vector<BidiShapeSpan> spans_;
  std::size_t span_ = 0;
  std::size_t byte_ = 0;
};

struct CoreTextGlyph {
  std::size_t slot;
  NativeShapedGlyph glyph;
};

void append_core_text_clusters(NativeShapeBuilder& builder,
                               std::vector<CoreTextGlyph>& glyphs, std::size_t byte_end);

} // namespace cgpui::detail
