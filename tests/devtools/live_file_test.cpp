#include "live_fixture.hpp"
#include "../../src/devtools/reload/reload_buffer_internal.hpp"

#include <thread>

namespace {
using namespace cgpui::devtools;
using namespace std::chrono_literals;

std::optional<LiveUpdate> next(LiveFile& watcher) {
  const auto end = std::chrono::steady_clock::now() + 4s;
  do {
    if (auto update = watcher.take()) return update;
    std::this_thread::sleep_for(5ms);
  } while (std::chrono::steady_clock::now() < end);
  return {};
}
} // namespace

int main() {
  live_test::Fixture fixture;
  const LiveSchema schema{"sample", {}, {{"gap", 0, 24}}, {}};
  const auto first = R"({"schema":1,"scene":"sample","theme":{"spacing":{"gap":10}}})";
  fixture.replace(first);
  const auto stamp = std::filesystem::last_write_time(fixture.file);
  LiveFile file(fixture.file, schema);
  auto one = next(file);
  if (!one || !one->result || one->result->spacing.at("gap") != 10) return 1;
  fixture.replace(first);
  std::ofstream(fixture.staging) << "not watched";
  std::this_thread::sleep_for(200ms);
  if (file.take()) return 2;
  fixture.replace(R"({"schema":1,"scene":"sample","theme":{"spacing":{"gap":11}}})");
  std::filesystem::last_write_time(fixture.file, stamp);
  auto two = next(file);
  if (!two || !two->result || two->revision != one->revision + 1 ||
      two->result->spacing.at("gap") != 11) return 3;
  fixture.replace(std::string(live_config_byte_limit + 1, 'x'));
  auto large = next(file);
  if (!large || large->result || large->result.error().line) return 4;
  fixture.replace("{");
  auto invalid = next(file);
  if (!invalid || invalid->result || !invalid->result.error().line) return 5;
  std::filesystem::remove(fixture.file);
  auto reset = next(file);
  if (!reset || reset->result != LivePatch{}) return 6;
  return detail::read_live_file(fixture.directory) ==
      detail::FileContents{detail::FileCondition::not_regular} ? 0 : 7;
}
