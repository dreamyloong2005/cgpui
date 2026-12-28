#include "cgpui/media/subtitles.hpp"

#include <algorithm>

namespace cgpui::media {

std::string_view Subtitles::at(Time position) const {
  const auto next = std::ranges::upper_bound(cues_, position, {}, &Cue::end);
  if (next == cues_.end() || position < next->start) return {};
  return next->text;
}

std::size_t Subtitles::size() const { return cues_.size(); }

} // namespace cgpui::media
