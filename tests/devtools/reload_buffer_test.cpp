#include "../../src/devtools/reload/reload_buffer_internal.hpp"

int main() {
  using namespace std::chrono_literals;
  using namespace cgpui::devtools;
  using namespace cgpui::devtools::detail;
  ReloadBuffer buffer;
  const SampleTime zero{};
  for (int i = 0; i < 100; ++i) {
    const auto now = zero + i * 1ms;
    buffer.observe(std::to_string(i), now);
    if (buffer.start(now)) return 1;
  }
  buffer.observe(std::string{"99"}, zero + 175ms);
  if (buffer.start(zero + 198ms)) return 2;
  auto old = buffer.start(zero + 199ms);
  if (!old || old->revision != 1 || std::get<std::string>(old->contents) != "99" ||
      buffer.start(zero + 299ms)) return 3;
  buffer.observe(std::string{"new"}, zero + 300ms);
  auto fresh = buffer.start(zero + 400ms);
  if (!fresh || fresh->revision != 2) return 4;
  buffer.finish({2, LivePatch{.spacing = {{"gap", 3}}}});
  buffer.finish({1, std::unexpected(LiveError{1, 2, "obsolete"})});
  buffer.finish({2, LivePatch{}});
  auto result = buffer.take();
  if (!result || !result->result || result->result->spacing.at("gap") != 3 || buffer.take()) return 5;
  buffer.observe(std::string{"third"}, zero + 500ms);
  auto third = buffer.start(zero + 600ms);
  if (!third) return 6;
  buffer.observe(FileCondition::removed, zero + 620ms);
  buffer.finish({third->revision, LivePatch{}});
  if (buffer.take()) return 7;
  auto missing = buffer.start(zero + 720ms);
  if (!missing || prepare(*missing, {}).result != LivePatch{}) return 8;
  buffer.finish(prepare(*missing, {}));
  buffer.observe(FileCondition::unreadable, zero + 750ms);
  if (buffer.take()) return 9;
  auto unreadable = buffer.start(zero + 850ms);
  if (!unreadable || prepare(*unreadable, {}).result) return 10;
  buffer.observe(FileCondition::unreadable, zero + 1s);
  return buffer.start(zero + 2s) ? 11 : 0;
}
