#include "live_fixture.hpp"
#include "../renderer-neutral/effect_fixture.hpp"
#include "cgpui/devtools/effect_feed.hpp"

#include <thread>

namespace {
using namespace cgpui::devtools;
using namespace std::chrono_literals;
std::optional<EffectUpdate> next(EffectFeed& feed) {
  const auto end = std::chrono::steady_clock::now() + 4s;
  do {
    if (auto update = feed.take()) return update;
    std::this_thread::sleep_for(5ms);
  } while (std::chrono::steady_clock::now() < end);
  return {};
}

std::string envelope(unsigned rev, std::string config, std::string package, std::string error = {}) {
  std::string out = "CGL1";
  const auto word = [&](std::size_t x) {
    for (int i = 0; i < 4; ++i) out += static_cast<char>((x >> (8 * i)) & 255);
  };
  word(rev); word(0); word(3); word(7);
  word(config.size()); word(package.size()); word(error.size());
  return out + config + package + error;
}
} // namespace

int main() {
  live_test::Fixture fixture;
  const auto bytes = effect_test::package();
  const auto program = std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size());
  const auto config = R"({"schema":1,"scene":"progress"})";
  EffectFeed feed(fixture.file, LiveSchema{.scene = "progress"});
  fixture.replace(envelope(1, config, program));
  auto first = next(feed);
  if (!first || !first->program || !first->live.result) return 1;
  fixture.replace(envelope(2, config, program) + "trailing");
  auto bad = next(feed);
  if (!bad || bad->live.result || bad->program) return 2;
  fixture.replace(envelope(3, "", "", "x.slang: syntax error"));
  auto rejected = next(feed);
  if (!rejected || rejected->program || rejected->live.result ||
      rejected->live.result.error().line != 3 || rejected->live.result.error().column != 7) return 3;
  fixture.replace(envelope(4, config, program.substr(1)));
  auto corrupt = next(feed);
  if (!corrupt || corrupt->live.result || corrupt->program) return 4;
  fixture.replace(envelope(5, "{", program));
  auto invalid = next(feed);
  if (!invalid || invalid->live.result || invalid->program) return 5;
  fixture.replace(envelope(6, config, program));
  auto last = next(feed);
  if (!last || !last->live.result || last->program != first->program) return 6;
  fixture.replace(envelope(4, "{", program));
  std::this_thread::sleep_for(100ms);
  return feed.take() ? 7 : 0;
}
