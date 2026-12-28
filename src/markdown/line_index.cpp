#include "line_window_internal.hpp"
#include "cgpui/ui/detail/text_grapheme.hpp"

#include <algorithm>

namespace cgpui::markdown::detail {

bool LineCheckpoints::can_rebase(std::uint64_t revision, std::string_view source,
                                 std::size_t begin, std::size_t end) const {
  // Bound work even when the first cluster is larger than the whole
  // viewport. No retained crossing can end within these 64 bytes.
  if (revision_ != revision || spans_.empty() || begin < base_ || begin > end ||
      end > source.size() || end - base_ > 64) return false;
  const auto seam = end - base_;
  if (!seam) return true;
  const auto line = source.substr(base_);
  if (line.substr(0, seam).find_first_of("\r\n") != line.npos) return false;
  // One lookahead scalar suffices to tell whether a cluster continues.
  // Don't infer an RI pairing from the code points nearest the splice.
  const auto prefix = line.substr(0, ::cgpui::detail::next_codepoint_boundary(line, seam));
  std::size_t at = 0;
  while (at < seam) at = next_cursor(prefix, at);
  return at == seam;
}

void LineCheckpoints::rebase(std::size_t removed, std::size_t inserted) {
  ++revision_;
  if (removed == inserted) return;
  std::size_t kept = 0;
  for (auto span : spans_) {
    span.begin = span.begin - removed + inserted;
    span.end = span.end - removed + inserted;
    if (span.begin / line_budget != span.end / line_budget) spans_[kept++] = span;
  }
  spans_.resize(kept);
}

void LineCheckpoints::keep_prefix(std::uint64_t revision, std::size_t begin) {
  if (revision != revision_ || begin <= base_ || spans_.empty()) return;
  // Even a cluster ending exactly at the splice can absorb an inserted
  // mark. Keep only spans whose lookahead scalar is also unchanged.
  const auto first = std::ranges::lower_bound(spans_, begin - base_, {}, &LineWindow::end);
  spans_.erase(first, spans_.end());
  ++revision_;
}

Crossings& LineCheckpoints::for_line(std::uint64_t revision, std::size_t base) {
  if (revision != revision_ || base != base_) {
    spans_.clear();
    revision_ = revision;
    base_ = base;
  }
  return spans_;
}

void index_near(std::string_view line, std::size_t base, std::size_t byte,
                std::vector<std::size_t>& offsets, Crossings* spans) {
  const auto left = byte - std::min(byte, line_budget);
  const auto right = byte + std::min(line_budget, line.size() - byte);
  const auto limit = left - std::min<std::size_t>(left, 64);
  auto start = left;
  while (start && !cursor_restart(line, start)) start = start > limit ? start - 1 : 0;

  // When a local restart is impossible, resume from a proven boundary.
  // Keep the spanning cluster itself if left is inside it.
  std::size_t slot = 0;
  const auto known = spans ? spans->size() : 0;
  bool covered = false;
  if (known) {
    slot = std::ranges::upper_bound(*spans, left, {}, &LineWindow::end) - spans->begin();
    if (slot) start = std::max(start, (*spans)[slot - 1].end);
    covered = slot < known && (*spans)[slot].begin <= left;
    if (covered) start = (*spans)[slot].begin;
  }
  // A long cluster can defeat the local search. Probe earlier windows
  // for a proven restart instead of walking every preceding cluster.
  // Never start inside an existing crossing, or infer RI parity locally.
  for (auto probe = left; !covered && probe - start > line_budget;) {
    probe -= line_budget;
    while (probe > start && ::cgpui::detail::is_utf8_continuation(line[probe])) --probe;
    if (cursor_restart(line, probe)) {
      start = probe;
      break;
    }
  }
  // A local restart can leave a gap before existing checkpoints. Fill
  // each gap in one insertion, not a suffix move per grid crossing.
  Crossings pending;
  const auto flush = [&] {
    if (pending.empty()) return;
    spans->insert(spans->begin() + slot, pending.begin(), pending.end());
    slot += pending.size();
    pending.clear();
  };
  auto grid = start / line_budget + 1;
  offsets.clear();
  offsets.push_back(base + start);
  for (auto pos = start; pos < line.size();) {
    const auto previous = pos;
    if (spans && slot < spans->size() && (*spans)[slot].begin == pos) {
      flush();
      pos = (*spans)[slot++].end;
      grid = pos / line_budget + 1;
    } else {
      pos = next_cursor(line, pos);
      if (spans && pos / line_budget >= grid) {
        if (slot == spans->size()) {
          spans->push_back({previous, pos});
          ++slot;
        } else pending.push_back({previous, pos});
        grid = pos / line_budget + 1;
      }
    }
    if (pos <= left) offsets.front() = base + pos;
    else offsets.push_back(base + pos);
    if (pos >= right) break;
  }
  flush();
}

} // namespace cgpui::markdown::detail
