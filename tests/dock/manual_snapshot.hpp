#pragma once

#include <string>

namespace lab::dock { class Workspace; }
namespace cgpui { class FrameObserver; }

namespace dock_test {

// UI thread only. The observer must belong to this workspace's runtime.
// Returns a single JSON object without a timestamp, newline or user content.
[[nodiscard]] std::string manual_snapshot(const lab::dock::Workspace& workspace,
                                          const cgpui::FrameObserver& observer);

} // namespace dock_test
