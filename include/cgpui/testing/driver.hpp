#pragma once

#include "cgpui/testing/locator.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <string_view>

namespace cgpui::testing {

enum class Step {
  ok, closed, frame_failed, unavailable, missing, ambiguous, disabled,
  not_routable, not_visible, occluded, not_focused, unhandled, cancelled, timeout,
};

// Borrows the session. Input steps draw a fresh frame, locate exactly one
// target, dispatch on TestApp, then observe a new successful frame.
class Driver {
 public:
  Driver(const FrameObserver& observer, TestAppWindow window);
  [[nodiscard]] Step refresh() const;
  [[nodiscard]] Step focus(const Locator& locator) const;
  [[nodiscard]] Step click(const Locator& locator) const;
  // Look for one descendant whose center is visible in the viewport.
  // Re-resolve both on each frame. Zero budget checks without scrolling.
  [[nodiscard]] Step scroll_to(const Locator& viewport, const Locator& target,
                               Point wheel_delta, std::size_t max_scrolls) const;
  [[nodiscard]] Step press(const Locator& locator, KeyboardKey key) const;
  // Semantic actions are not clicks. The driver resolves and supplies the
  // current element id rather than trusting an id supplied by the caller.
  [[nodiscard]] Step action(const Locator& locator, AccessibilityActionRequested action) const;
  [[nodiscard]] Step wait_for_value(const Locator& locator, std::string_view value,
                                    std::size_t frame_budget) const;

 private:
  [[nodiscard]] Step find(const Locator& locator, std::shared_ptr<const NodeSample>& result) const;
  const FrameObserver& observer_;
  TestAppWindow window_;
};

} // namespace cgpui::testing
