#pragma once

#include "cgpui/media/decoder.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace cgpui::media {

class Subtitles {
 public:
  static constexpr std::size_t max_bytes = 1024 * 1024;

  // UTF-8 SRT, numbered from 1. Up to 10,000 non-overlapping cues of
  // 1-2 literal lines (512 bytes each). Limit violations return Error::limit;
  // malformed input returns Error::corrupt. No views into input are kept.
  [[nodiscard]] static Result<Subtitles> parse_srt(std::string_view input);

  // Borrowed for the lifetime of this track. Empty outside [start, end).
  // The two lines of a cue are joined by a single LF.
  [[nodiscard]] std::string_view at(Time position) const;
  [[nodiscard]] std::size_t size() const;

 private:
  struct Cue {
    Time start, end;
    std::string text;
  };
  std::vector<Cue> cues_;
};

} // namespace cgpui::media
