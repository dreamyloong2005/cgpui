#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace cgpui::markdown::detail {

// Leave headroom below Wayland's 4000-byte surrounding-text limit.
inline constexpr std::size_t line_budget = 3840;

struct LineWindow {
  std::size_t begin, end;
};

// Sparse, exact grapheme spans crossing a line_budget grid line. A single
// oversized cluster gets just one entry. Never keep views into the source.
using Crossings = std::vector<LineWindow>;
class LineCheckpoints {
 public:
  Crossings& for_line(std::uint64_t revision, std::size_t base);
  // Both versions must prove the start of their common suffix is a stop.
  [[nodiscard]] bool can_rebase(std::uint64_t revision, std::string_view source,
                                std::size_t begin, std::size_t end) const;
  void rebase(std::size_t removed, std::size_t inserted);
  // Preserve only complete crossings strictly before a successful splice.
  void keep_prefix(std::uint64_t revision, std::size_t begin);

 private:
  std::uint64_t revision_ = 0;
  std::size_t base_ = 0;
  Crossings spans_;
};

[[nodiscard]] bool cursor_restart(std::string_view line, std::size_t at);
// Advance from a known boundary, including Markdown's skin-tone handling.
[[nodiscard]] std::size_t next_cursor(std::string_view line, std::size_t at);

// Return the editor's grapheme boundaries around a local byte, including
// a neighbour on each side when available. Absolute offsets start at base.
void index_near(std::string_view line, std::size_t base, std::size_t byte,
                std::vector<std::size_t>& boundaries, Crossings* spans = nullptr);
[[nodiscard]] LineWindow line_window(std::string_view line, std::size_t head,
                                    Crossings* spans = nullptr, bool prefer_previous = false);

} // namespace cgpui::markdown::detail
