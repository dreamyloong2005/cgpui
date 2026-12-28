#include "cgpui/media/subtitles.hpp"

#include <algorithm>
#include <cstdio>
#include <iostream>

using namespace cgpui::media;
using namespace std::chrono_literals;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
bool fails(std::string_view input, Error expected = Error::corrupt) {
  const auto result = Subtitles::parse_srt(input);
  return !result && result.error() == expected;
}

std::string stamp(int ms) {
  char text[32];
  std::snprintf(text, sizeof(text), "00:00:%02d,%03d", ms / 1000, ms % 1000);
  return text;
}

std::string header(int index) {
  return std::to_string(index) + "\n" + stamp(index - 1) + " --> " + stamp(index) + "\n";
}
} // namespace

int main() {
  std::string input = "\xef\xbb\xbf" "1\r\n00:00:01,002 --> 00:00:02,123\r\n"
                      "<b>\xe4\xb8\xad</b>\r\n\xc3\xa9 &amp; \xf0\x9f\x8e\xb5\r\n\r\n"
                      "2\n00:00:02,123 --> 00:00:03,000\n  second  \n\n"
                      "3\n99:59:59,998 --> 99:59:59,999\nlast";
  const auto track = Subtitles::parse_srt(input);
  input.assign(input.size(), 'x');
  CHECK(track && track->size() == 3);
  const auto first = track->at(1002ms);
  CHECK(first == "<b>\xe4\xb8\xad</b>\n\xc3\xa9 &amp; \xf0\x9f\x8e\xb5");
  CHECK(track->at(Time::min()).empty() && track->at(1002ms - 1us).empty());
  CHECK(track->at(2123ms - 1us).data() == first.data());
  CHECK(track->at(2123ms) == "  second  " && track->at(3s).empty());
  CHECK(track->at(359999998ms - 1us).empty() && track->at(359999998ms) == "last");
  CHECK(track->at(359999999ms).empty() && track->at(Time::max()).empty());
  CHECK(track->at(1002ms) == first);

  for (const auto* input_error : {"", "\xef\xbb\xbf", "1", "1\n", "1\n\nhello", "\n1\n",
                                  "1\n00:00:00,000 --> 00:00:00,001\n\nhello"})
    CHECK(fails(input_error));
  const auto cue = header(1);
  for (const auto* number : {"0", "01", "2", "+1", " 1", "1 ", "\xef\xbb\xbf\xef\xbb\xbf" "1"})
    CHECK(fails(number + cue.substr(1) + "a"));
  for (const auto* timing : {"00:00:00,001 --> 00:00:00,001", "00:00:00,002 --> 00:00:00,001",
                             "00:00:00,000 --> 00:60:00,000", "00:00:00,000 --> 00:00:60,000",
                             "00:00:00,00x --> 00:00:00,001", "00:00:00.000 --> 00:00:00.001",
                             "00:00:00,000 --> 00:00:00,01", "00:00:00,000 ->  00:00:00,001",
                             "00:00:00,000 --> 00:00:00,001 X1:10", "0:00:00,000 --> 00:00:00,001"})
    CHECK(fails(std::string("1\n") + timing + "\na"));
  CHECK(fails(cue + "a\n\n" + header(3) + "b"));
  CHECK(fails(cue + "a\n\n" + cue + "b"));
  CHECK(fails(cue + "a\n\n2\n00:00:00,000 --> 00:00:00,002\nb"));
  CHECK(fails("1\n00:00:01,000 --> 00:00:02,000\na\n\n" + header(2) + "b"));
  CHECK(fails(cue + "a\n\n\n" + header(2) + "b"));
  CHECK(!Subtitles::parse_srt(cue + "a\n" + header(2) + "b"));

  for (const auto* bad : {"", "   ", "\t", "x\r", "a\rb", "\x01", "\x7f", "\xc2\x80", "\xc2\x9f",
                          "\x80", "\xc0\xaf", "\xc2", "\xe2\x82", "\xf0\x9f\x92", "\xe2\x28\xa1",
                          "\xe0\x80\xaf", "\xf0\x80\x80\xaf", "\xed\xa0\x80", "\xf4\x90\x80\x80",
                          "\xf5\x80\x80\x80", "\xff", "\xe2\x80\xa8", "\xe2\x80\xa9", "a\xef\xbb\xbf"})
    CHECK(fails(cue + bad));
  CHECK(fails(cue + "ok\n" + std::string("a\0b", 3)));
  CHECK(fails(cue + "a\nb\nc", Error::limit));
  const std::string line(512, 'a');
  const auto two = Subtitles::parse_srt(cue + line + "\n" + line + "\n");
  CHECK(two && two->at(0us) == line + "\n" + line);
  CHECK(fails(cue + line + "b", Error::limit));
  CHECK(fails(cue + "ok\n" + line.substr(1) + "\xc3\xa9", Error::limit));

  std::string many;
  for (int i = 1; i <= 10000; ++i) many += header(i) + "x\n\n";
  const auto all = Subtitles::parse_srt(many);
  CHECK(all && all->size() == 10000 && all->at(10s - 1us) == "x" && all->at(10s).empty());
  CHECK(fails(many + header(10001) + "x", Error::limit));
  std::size_t remaining = Subtitles::max_bytes - many.size();
  std::string full;
  for (const auto ch : many) {
    if (ch == 'x') {
      const auto count = std::min<std::size_t>(remaining, 511);
      full.append(count, 'x');
      remaining -= count;
    }
    full += ch;
  }
  CHECK(full.size() == Subtitles::max_bytes && Subtitles::parse_srt(full));
  CHECK(fails(full + '\n', Error::limit));
  return 0;
}
