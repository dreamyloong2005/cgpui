#include "workspace_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::markdown {
namespace {

bool same(Color a, Color b) {
  return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

} // namespace

Workspace::Workspace() : state_(std::make_unique<State>()) {}
Workspace::~Workspace() = default;
Editor& Workspace::editor() { return state_->editor; }
const Editor& Workspace::editor() const { return state_->editor; }
std::size_t Workspace::first_line() const { return state_->top; }
std::size_t Workspace::visible_lines() const { return state_->rows.size(); }
std::size_t Workspace::projected_lines() const { return state_->projected; }
std::size_t Workspace::measured_table_cells() const { return state_->measured_cells; }
bool Workspace::preview_active() const { return state_->rich; }
bool Workspace::search_open() const { return state_->search->open; }
bool Workspace::composing() const { return state_->preedit.has_value() || state_->search->composing(); }

Rect Workspace::State::line_rect(std::size_t index, bool preview) const {
  const auto& pane = panes[preview];
  const auto pan = rows[index].literal ? rows[index].pan : scroll[preview];
  return {{pane.origin.x + inset - pan, pane.origin.y + inset + pitch * index},
          {std::max(pane.size.width - 2 * inset, rows[index].width[preview]), pitch}};
}

void Workspace::State::project() {
  const auto& doc = editor.document();
  const auto head = doc.line_at(editor.head());
  if (reveal || last_head != editor.head()) {
    if (head < top) top = head;
    if (head >= top + capacity) top = head + 1 - capacity;
  }
  reveal = false;
  const auto count = std::min(capacity, doc.line_count());
  top = std::min(top, doc.line_count() - count);
  std::vector<Row> visible;
  visible.reserve(count);
  projected = 0;
  if (table_sizing == TableSizing::adaptive) reuse_table_page(count);
  // The cache is bounded by the last visible page. A saved block ID
  // remains valid after preceding text moves, unlike an absolute offset.
  for (auto i = top; i < top + count; ++i) {
    const auto at = doc.line_start(i);
    const auto block = doc.block_at(at).value_or(Block{0, BlockKind::blank, at, at});
    const auto local = at - block.begin;
    const auto cached = std::ranges::find_if(rows, [&](const Row& row) {
      return row.id == block.id && row.local == local;
    });
    visible.push_back(project_row(i, block, cached != rows.end() ? &*cached : nullptr));
  }
  last_head = editor.head();
  rows.swap(visible);
  cached_top = top;
  cached_lines = doc.line_count();
  layout_tables(visible);
}

bool Workspace::layout(Rect bounds, DpiScale scale, const WorkbenchTheme& theme) {
  auto& s = *state_;
  auto [x, y] = bounds.origin;
  auto [w, h] = bounds.size;
  s.ready = w >= 540 && h >= 180 && std::isfinite(x + w) && std::isfinite(y + h) &&
            scale.value > 0 && std::isfinite(scale.value);
  if (!s.ready) {
    s.rows.clear();
    s.measured_cells = s.projected = 0;
    s.cancel_composition();
    s.search->open = s.search->restore = false;
    return false;
  }
  if (s.search->open) {
    s.search->layout(bounds, scale, theme);
    y += detail::SearchPanel::height;
    h -= detail::SearchPanel::height;
  }
  const auto width = (w - 12) * 0.5F;
  s.panes = {Rect{{x, y}, {width, h}}, Rect{{x + width + 12, y}, {width, h}}};
  s.capacity = static_cast<std::size_t>(std::min((h - 2 * State::inset) / State::pitch, 1024.0F));
  const auto backend = default_text_shaping_backend();
  if (s.backend != backend || s.scale.value != scale.value || s.theme.font != theme.font ||
      s.theme.dark != theme.dark || s.theme.high_contrast != theme.high_contrast ||
      !same(s.theme.accent, theme.accent) || !same(s.theme.text, theme.text) ||
      !same(s.theme.text_muted, theme.text_muted) || !same(s.theme.surface_alt, theme.surface_alt))
    s.rows.clear();
  s.backend = backend;
  s.scale = scale;
  s.theme = theme;
  // Replaying a preview transaction in source mode restores its active
  // field, never an invisible multi-cell clipboard/delete operation.
  if (!s.rich) s.exit_table_range();
  s.project();
  s.place();
  return true;
}

} // namespace cgpui::markdown
