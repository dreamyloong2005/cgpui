#pragma once

#include "cgpui/dock/display.hpp"
#include "cgpui/platform/platform_window.hpp"
#include "cgpui/ui/runtime_window_options.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace lab::dock {

enum class System { unavailable, win32, x11, wayland, cocoa };

struct Frame {
  cgpui::Rect bounds;
  cgpui::Size decoration;
  cgpui::DockClient client;
  std::uintptr_t id;
};

// Only the adapter owns native coordinates and handles. Null frame/display
// data is not evidence of a disconnected monitor.
class Desktop {
 public:
  using Record = cgpui::WindowRuntimeRecord;
  virtual ~Desktop() = default;
  virtual System system(const Record& record) const = 0;
  virtual std::vector<cgpui::DockDisplay> displays(const Record& main) const = 0;
  [[nodiscard]] std::vector<cgpui::DockDisplay> ordered_displays(const Record& main) const;
  using DisplayState = std::optional<cgpui::PlatformWindowDisplayState>;
  virtual DisplayState display_state(const Record& record) const;
  virtual std::optional<Frame> frame(const Record& record) const = 0;
  virtual std::uintptr_t hit(const Record& source, cgpui::Point desktop) const = 0;
  virtual void prepare(cgpui::WindowOptions& options, cgpui::Rect bounds,
                       const Record* main) const = 0;
  virtual bool apply(const Record& record, cgpui::Rect bounds) const = 0;
};

const Desktop& native_desktop();
const char* system_name(System system);

} // namespace lab::dock
