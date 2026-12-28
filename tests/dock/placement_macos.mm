#include "placement_request.hpp"
#include "cgpui/platform/platform_window.hpp"
#include "cgpui/ui/runtime_window_options.hpp"

#import <AppKit/AppKit.h>
#import <QuartzCore/CAMetalLayer.h>

#include <optional>

namespace dock_test {
namespace {
using State = cgpui::PlatformWindowDisplayState;

NSWindow* owned(const cgpui::WindowRuntimeRecord& child) {
  if (![NSThread isMainThread] || !child.active || !child.owns_window || !child.window ||
      child.descriptor.kind != cgpui::WindowKind::floating || !child.parent_runtime_id.value ||
      child.window->state().close_requested) return nil;
  const auto surface = child.window->native_surface();
  const auto* metal = std::get_if<cgpui::MetalSurfaceHandle>(&surface);
  if (!metal || !metal->layer) return nil;
  CAMetalLayer* layer = (__bridge CAMetalLayer*)metal->layer;
  for (NSWindow* window in [NSApp windows]) {
    if ([[window contentView] layer] != layer) continue;
    // A miniaturized window can be invisible; it must remain restorable.
    if ([window isMiniaturized] || ([window isVisible] && [window windowNumber] > 0)) return window;
  }
  return nil;
}

State observed(NSWindow* window) {
  if ([window isMiniaturized]) return State::minimized;
  if ([window styleMask] & NSWindowStyleMaskFullScreen) return State::fullscreen;
  if ([window isZoomed]) return State::maximized;
  return State::normal;
}
} // namespace

bool placement_supported(const cgpui::WindowRuntimeRecord& child) {
  return owned(child) != nil;
}

std::optional<cgpui::PlatformWindowDisplayState> observed_placement_state(
    const cgpui::WindowRuntimeRecord& child) {
  NSWindow* window = owned(child);
  if (!window) return std::nullopt;
  return observed(window);
}

bool request_placement_state(const cgpui::WindowRuntimeRecord& child, State target) {
  NSWindow* window = owned(child);
  if (!window) return false;
  const auto current = observed(window);
  if (current == target) return true;
  // Never combine two AppKit transitions. The probe waits for a stable
  // native state and checks geometry independently after normal returns.
  if (current == State::normal) return child.window->request_display_state(target);
  if (target != State::normal) return false;

  // The generic normal request deminiaturizes only. Zoom and fullscreen
  // are toggles, so issue them only to exit the corresponding observed state.
  if (current == State::maximized) {
    [window zoom:nil];
    return true;
  }
  if (current == State::fullscreen) {
    [window toggleFullScreen:nil];
    return true;
  }
  return current == State::minimized && child.window->request_display_state(State::normal);
}

} // namespace dock_test
