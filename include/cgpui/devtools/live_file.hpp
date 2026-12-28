#pragma once

#include "cgpui/devtools/live_config.hpp"

#include <filesystem>
#include <memory>
#include <optional>

namespace cgpui::devtools {

struct LiveUpdate {
  std::uint64_t revision;
  LiveResult result;
};

// One explicitly named local file. A stable deletion is an empty patch.
// The worker owns no runtime objects. Drain the latest result between UI frames.
class LiveFile {
 public:
  LiveFile(std::filesystem::path path, LiveSchema schema);
  ~LiveFile();
  LiveFile(const LiveFile&) = delete;
  LiveFile& operator=(const LiveFile&) = delete;
  [[nodiscard]] std::optional<LiveUpdate> take();

 private:
  struct State;
  std::unique_ptr<State> state_;
};

} // namespace cgpui::devtools
