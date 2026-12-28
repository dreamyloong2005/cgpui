#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace cgpui::markdown {

enum class BlockKind { heading, paragraph, list, quote, fence, table, blank };

struct Block {
  std::uint64_t id;
  BlockKind kind;
  std::size_t begin;
  std::size_t end;
  bool operator==(const Block&) const = default;
};

// A single UTF-8 source. Blocks partition its bytes into half-open ranges,
// including original line endings. Views are borrowed until the next edit.
class Document {
 public:
  Document() = default;
  // Reset assigns new IDs. Replacing gives changed blocks new IDs but
  // preserves unchanged blocks, including the shifted suffix.
  [[nodiscard]] bool reset(std::string_view utf8);
  [[nodiscard]] bool replace(std::size_t begin, std::size_t end, std::string_view utf8);
  [[nodiscard]] std::string_view source() const;
  [[nodiscard]] std::span<const Block> blocks() const;
  // EOF has no containing block, even if the final physical line is empty.
  [[nodiscard]] std::optional<Block> block_at(std::size_t byte) const;
  // Zero-based physical lines. CR, LF and CRLF terminate the preceding
  // line, but are not included in line(). There is always at least one row.
  [[nodiscard]] std::size_t line_count() const;
  [[nodiscard]] std::size_t line_at(std::size_t byte) const;
  [[nodiscard]] std::size_t line_start(std::size_t row) const;
  [[nodiscard]] std::string_view line(std::size_t row) const;
  // Blocks parsed in the last successful operation, not shifted suffix entries.
  [[nodiscard]] std::size_t parsed_blocks() const;

 private:
  friend class Editor;
  // Private: only use the table fast path after proving the same table survives.
  bool splice(std::size_t begin, std::size_t end, std::string_view text, bool checked_table);
  void update_lines(std::size_t begin, std::size_t end, std::size_t after);
  std::string source_;
  std::vector<Block> blocks_;
  std::vector<std::size_t> starts_; // First line begins implicitly at zero.
  std::uint64_t next_id_ = 1;
  std::size_t parsed_ = 0;
};

} // namespace cgpui::markdown
