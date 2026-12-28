#pragma once

#include "cgpui/markdown/editor.hpp"
#include "editor_inline_scope_internal.hpp"

namespace cgpui::markdown::detail {

// A transient projection of one editable body, independent of the viewport.
// No generated bullets, image placeholders, cell separators or URL bytes.
struct VisibleText {
  explicit VisibleText(std::string_view body);

  std::string_view source;
  std::vector<std::size_t> mates;
  std::vector<InlineSpan> spans;
  std::string text;
  std::vector<std::size_t> bytes;
  std::vector<std::size_t> stops;

  [[nodiscard]] std::size_t display(std::size_t raw) const;
  [[nodiscard]] std::size_t start(std::size_t visible) const;
  [[nodiscard]] std::optional<std::size_t> split(std::size_t raw) const;
  [[nodiscard]] std::optional<LineWindow> placeholder(std::size_t raw) const;
  [[nodiscard]] std::optional<LineWindow> adjacent(std::size_t visible, int direction) const;
  [[nodiscard]] std::optional<InlineChange> rewrite(LineWindow range, LineWindow selection,
                                                     std::string_view insert) const;
  [[nodiscard]] std::optional<std::string> portion(std::size_t stop, bool left) const;
  [[nodiscard]] bool preserves(LineWindow range, const InlineChange& edit, LineWindow gap = {}) const;
};

[[nodiscard]] bool expanded_preview(std::string_view line, InlineScope scope);
[[nodiscard]] std::optional<InlineScope> visible_scope(const Document& doc, std::size_t row, std::size_t pos);
[[nodiscard]] bool visible_rule(const Document& doc, std::size_t row);
[[nodiscard]] std::optional<std::size_t> visible_break(const Document& doc, std::size_t pos);
[[nodiscard]] bool safe_edges(const Document& doc, std::size_t first, std::size_t last);

// The clipboard must own its snapshot before invoking any application callbacks.
[[nodiscard]] std::optional<std::string> copy_visible_selection(const Editor& editor);

} // namespace cgpui::markdown::detail
