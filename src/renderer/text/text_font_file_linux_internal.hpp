#pragma once

#include <iosfwd>
#include <memory>

namespace cgpui {

struct FontFileSnapshot {
  std::unique_ptr<char[]> bytes;
  unsigned int size = 0;
};

// Owned bytes for a read-only HarfBuzz blob, independent of file lifetime.
[[nodiscard]] FontFileSnapshot read_font_snapshot(std::istream& file);

} // namespace cgpui
