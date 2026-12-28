#pragma once

#include "cgpui/renderer/text/text_visual.hpp"

#include <vector>

namespace cgpui::detail {

// At one x, preserve first encounter order. A shared stop entered from
// the left uses the left column's edge, and vice versa from the right.
struct VisualStop {
  TextVisualCaret first, last;
};

class Coincident {
 public:
  template<class Visit>
  bool column(std::size_t begin, std::size_t end, std::size_t i, std::size_t count,
              bool rtl, bool advances, Visit visit) {
    const TextVisualCaret start{begin, TextCaretAffinity::downstream}, finish{end, TextCaretAffinity::upstream};
    add(rtl ? finish : start, i + rtl, count);
    if (advances && !flush(visit)) return false;
    add(rtl ? start : finish, i + !rtl, count);
    return true;
  }

 private:
  void add(TextVisualCaret edge, std::size_t boundary, std::size_t count) {
    for (std::size_t i = 0; i < used_; ++i) {
      if (pair_[i].first.byte_offset == edge.byte_offset) {
        pair_[i].last = edge;
        return;
      }
    }
    if (used_ < 2) {
      pair_[used_++] = {edge, edge};
      return;
    }
    // Only zero advances can produce more than two stops. In a run of
    // controls, aliases need not be adjacent. Index by logical boundary
    // to keep this linear; ignore stale indices from the preceding x.
    if (index_.empty()) index_.resize(count + 1);
    auto& slot = index_[boundary];
    if (slot < extra_.size() && extra_[slot].first.byte_offset == edge.byte_offset) {
      extra_[slot].last = edge;
    } else {
      slot = extra_.size();
      extra_.push_back({edge, edge});
    }
  }

 public:
  template<class Visit>
  bool flush(Visit visit) {
    bool more = true;
    for (std::size_t i = 0; more && i < used_; ++i) more = visit(pair_[i]);
    for (const auto& stop : extra_) {
      if (!more) break;
      more = visit(stop);
    }
    used_ = 0;
    extra_.clear();
    return more;
  }

 private:
  VisualStop pair_[2];
  std::size_t used_ = 0;
  std::vector<VisualStop> extra_;
  std::vector<std::size_t> index_;
};

} // namespace cgpui::detail
