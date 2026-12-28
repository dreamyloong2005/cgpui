#include "drop_desktop.hpp"

#include <algorithm>

namespace dock_test {
using namespace cgpui;
using namespace lab::dock;

DropDesktop::DropDesktop(const Desktop& delegate) : delegate_(delegate) {}

void DropDesktop::begin() {
  calls_ = 0;
  recording_ = true;
}

std::uintptr_t DropDesktop::hit(const Record& source, Point p) const {
  const auto id = delegate_.hit(source, p);
  if (recording_) {
    ++calls_;
    id_ = id;
    point_ = p;
  }
  return id;
}

DropReadout DropDesktop::finish(std::uintptr_t root, std::uintptr_t source,
                                std::span<const DockDisplay> outputs) {
  const auto calls = recording_ ? calls_ : 0;
  recording_ = false;
  const auto id = id_;
  id_ = 0;
  if (calls != 1) return {calls ? "multiple" : "not-queried", "unknown"};
  const bool inside = std::ranges::any_of(outputs, [&](const DockDisplay& display) {
    return contains(display.work, point_);
  });
  return {!id ? "none" : id == root ? "root" : id == source ? "floating" : "other",
          outputs.empty() ? "unknown" : inside ? "inside" : "outside"};
}

System DropDesktop::system(const Record& r) const { return delegate_.system(r); }
Desktop::DisplayState DropDesktop::display_state(const Record& r) const { return delegate_.display_state(r); }
std::vector<DockDisplay> DropDesktop::displays(const Record& r) const { return delegate_.displays(r); }
std::optional<Frame> DropDesktop::frame(const Record& r) const { return delegate_.frame(r); }
void DropDesktop::prepare(WindowOptions& options, Rect bounds, const Record* main) const {
  delegate_.prepare(options, bounds, main);
}
bool DropDesktop::apply(const Record& r, Rect bounds) const { return delegate_.apply(r, bounds); }
} // namespace dock_test
