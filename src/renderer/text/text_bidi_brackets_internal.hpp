#pragma once

#include "text_bidi_data_internal.hpp"
#include "text_bidi_columns_internal.hpp"

#include <span>

namespace cgpui::detail {

[[nodiscard]] char32_t bidi_column_base(std::string_view text, BidiBytes column);
[[nodiscard]] bool needs_bidi_shaping(std::string_view text);

// W7 has run. Resolve bracket pairs within this sequence before N1/N2.
void resolve_bidi_brackets(std::string_view text, BidiColumns columns,
                           std::span<BidiClass> types, BidiClass base, BidiClass sos);

} // namespace cgpui::detail
