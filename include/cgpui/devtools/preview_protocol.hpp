#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace cgpui::devtools {

enum class PreviewOp { invalid, windows, tree, pick, act, wait, capture, reload, handoff };

// This is a decoded request, not permission to run it. The scene owner must
// validate current window identity and its own key/action and capture grants.
struct PreviewRequest {
  std::uint64_t id = 0, window = 0, generation = 0;
  std::uint32_t timeout_ms = 0;
  PreviewOp op = PreviewOp::invalid;
  std::string argument;
  std::string_view error;
};

// One instance per private, ordered stream. A syntactically valid request ID
// is consumed even if its operation is subsequently refused.
class PreviewProtocol {
 public:
  [[nodiscard]] PreviewRequest decode(std::string_view line);

 private:
  std::uint64_t last_id_ = 0;
};

} // namespace cgpui::devtools
