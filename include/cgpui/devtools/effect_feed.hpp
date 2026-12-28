#pragma once

#include "cgpui/devtools/live_file.hpp"
#include "cgpui/renderer/effect_program.hpp"

namespace cgpui::devtools {

struct EffectUpdate {
  LiveUpdate live;
  EffectHandle program;
};

// Read the latest complete, atomically published preview from a trusted local
// producer. Parsing runs off the UI thread and never owns a renderer.
class EffectFeed {
 public:
  EffectFeed(std::filesystem::path path, LiveSchema schema);
  ~EffectFeed();
  EffectFeed(const EffectFeed&) = delete;
  EffectFeed& operator=(const EffectFeed&) = delete;
  [[nodiscard]] std::optional<EffectUpdate> take();

 private:
  struct State;
  std::unique_ptr<State> state_;
};

} // namespace cgpui::devtools
