#include "cgpui/media/subtitles.hpp"

#include <optional>
#include <utility>

namespace cgpui::media {
namespace {
constexpr std::size_t max_cues = 10000;
constexpr std::size_t max_line_bytes = 512;

std::string_view take_line(std::string_view& input) {
  const auto end = input.find('\n');
  if (end == input.npos) return std::exchange(input, {});
  auto line = input.substr(0, end);
  input.remove_prefix(end + 1);
  if (line.ends_with('\r')) line.remove_suffix(1);
  return line;
}

std::optional<Time> timestamp(std::string_view text) {
  constexpr std::string_view pattern = "00:00:00,000";
  if (text.size() != pattern.size()) return {};
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (pattern[i] == '0' ? text[i] < '0' || text[i] > '9' : text[i] != pattern[i]) return {};
  }
  const auto pair = [&](int i) { return (text[i] - '0') * 10 + (text[i + 1] - '0'); };
  if (pair(3) >= 60 || pair(6) >= 60) return {};
  const int seconds = pair(0) * 3600 + pair(3) * 60 + pair(6);
  return std::chrono::milliseconds{seconds * 1000 + pair(9) * 10 + (text[11] - '0')};
}

bool plain_text(std::string_view line) {
  if (line.find_first_not_of(' ') == line.npos) return false;
  for (std::size_t i = 0; i < line.size();) {
    const auto first = static_cast<unsigned char>(line[i++]);
    if (first < 0x80) {
      if (first < 0x20 || first == 0x7f) return false;
      continue;
    }
    if (first < 0xc2 || first > 0xf4) return false;
    const int extra = first < 0xe0 ? 1 : first < 0xf0 ? 2 : 3;
    std::uint32_t code = first & (0x3f >> extra);
    for (int n = 0; n < extra; ++n) {
      if (i == line.size()) return false;
      const auto byte = static_cast<unsigned char>(line[i++]);
      if ((byte & 0xc0) != 0x80) return false;
      code = (code << 6) | (byte & 0x3f);
    }
    if ((extra == 2 && code < 0x800) || (extra == 3 && code < 0x10000) ||
        (code >= 0xd800 && code <= 0xdfff) || code > 0x10ffff) return false;
    if (code < 0xa0 || code == 0x2028 || code == 0x2029 || code == 0xfeff) return false;
  }
  return true;
}

Result<std::string> caption(std::string_view& input) {
  std::string text;
  for (int n = 0; !input.empty(); ++n) {
    const auto line = take_line(input);
    if (line.empty()) break;
    if (n >= 2 || line.size() > max_line_bytes) return std::unexpected(Error::limit);
    if (!plain_text(line)) return std::unexpected(Error::corrupt);
    if (n) text += '\n';
    text += line;
  }
  if (text.empty()) return std::unexpected(Error::corrupt);
  return text;
}
} // namespace

Result<Subtitles> Subtitles::parse_srt(std::string_view input) {
  if (input.size() > max_bytes) return std::unexpected(Error::limit);
  if (input.starts_with("\xef\xbb\xbf")) input.remove_prefix(3);
  if (input.empty()) return std::unexpected(Error::corrupt);
  Subtitles track;
  while (!input.empty()) {
    if (track.cues_.size() == max_cues) return std::unexpected(Error::limit);
    if (take_line(input) != std::to_string(track.cues_.size() + 1)) return std::unexpected(Error::corrupt);
    const auto timing = take_line(input);
    if (timing.size() != 29 || timing.substr(12, 5) != " --> ") return std::unexpected(Error::corrupt);
    const auto start = timestamp(timing.substr(0, 12));
    const auto end = timestamp(timing.substr(17));
    if (!start || !end || *start >= *end || (!track.cues_.empty() && *start < track.cues_.back().end))
      return std::unexpected(Error::corrupt);
    auto text = caption(input);
    if (!text) return std::unexpected(text.error());
    track.cues_.push_back({*start, *end, std::move(*text)});
  }
  return track;
}

} // namespace cgpui::media
