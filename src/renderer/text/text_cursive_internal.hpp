#pragma once

#include "cgpui/renderer/text/text_shaping_backend.hpp"

namespace cgpui::detail {

// Shared by script reporting and rich-text context selection. These are
// script ranges, not joining types: the native shaper resolves joining.
[[nodiscard]] constexpr TextShapingScript cursive_script(char32_t cp) {
  using Script = TextShapingScript;
  if (cp < 0x0600) return Script::common;
  if (cp <= 0x06ff || (cp >= 0x0750 && cp <= 0x077f) ||
      (cp >= 0x0870 && cp <= 0x08ff)) return Script::arabic;
  if ((cp >= 0x070f && cp <= 0x074a) || (cp >= 0x074d && cp <= 0x074f) ||
      (cp >= 0x0860 && cp <= 0x086a)) return Script::syriac;
  if ((cp >= 0x07ca && cp <= 0x07f5) || cp == 0x07fa || cp == 0x07fd) return Script::nko;
  if (cp >= 0x0840 && cp <= 0x085b) return Script::mandaic;
  if (cp >= 0x1e900 && cp <= 0x1e94b) return Script::adlam;
  return Script::common;
}

} // namespace cgpui::detail
