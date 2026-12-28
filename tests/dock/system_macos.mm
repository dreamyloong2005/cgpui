#include "system_input.hpp"

#import <AppKit/AppKit.h>
#import <QuartzCore/CAMetalLayer.h>

#include <cmath>

namespace dock_test {
namespace {

NSWindow* owned(const Record& source) {
  if (![NSThread isMainThread] || !source.active || !source.window) return nil;
  const auto surface = source.window->native_surface();
  const auto* metal = std::get_if<cgpui::MetalSurfaceHandle>(&surface);
  if (!metal || !metal->layer) return nil;
  CAMetalLayer* layer = (__bridge CAMetalLayer*)metal->layer;
  for (NSWindow* window in [NSApp windows]) {
    if ([[window contentView] layer] == layer && [window isVisible] &&
        ![window isMiniaturized] && [window windowNumber] > 0) return window;
  }
  return nil;
}

bool focused(NSWindow* window) {
  return window && [NSApp isActive] && [window isMainWindow] && [window isKeyWindow] &&
         [window firstResponder] == [window contentView];
}

bool escape(NSWindow* window) {
  if (!focused(window)) return false;
  const auto key = [window](NSEventType type) {
    return [NSEvent keyEventWithType:type location:NSZeroPoint modifierFlags:0
                           timestamp:[[NSProcessInfo processInfo] systemUptime]
                        windowNumber:[window windowNumber] context:nil
                          characters:@"\x1b" charactersIgnoringModifiers:@"\x1b"
                           isARepeat:NO keyCode:53];
  };
  NSEvent* down = key(NSEventTypeKeyDown);
  NSEvent* up = key(NSEventTypeKeyUp);
  if ([down window] != window || [up window] != window) return false;
  [NSApp postEvent:down atStart:NO];
  [NSApp postEvent:up atStart:NO];
  return true;
}

} // namespace

const char* input_name() { return "appkit-queue"; }

bool active(const Record& source) { return focused(owned(source)); }

bool captured(const Record& source) {
  if (!owned(source)) return false;
  // AppKit capture is the platform's local event monitor, not a global grab.
  const auto state = source.window->pointer_capture_state();
  return state.supported && state.captured;
}

bool send(const Record& source, Input input, cgpui::Point p) {
  if (input == Input::close) return false;
  NSWindow* window = owned(source);
  if (!window) return false;
  if (input == Input::activate) {
    if (![window canBecomeKeyWindow] || ![window canBecomeMainWindow]) return false;
    [window makeKeyAndOrderFront:nil];
    return true; // The probe waits for the key, main and first responder state.
  }
  if (input == Input::escape) return escape(window);
  if (!std::isfinite(p.x) || !std::isfinite(p.y)) return false;
  if (input == Input::down && !focused(window)) return false;
  if (input == Input::move && !captured(source)) return false;

  // The content view is flipped. Convert points to the source window's base
  // coordinates once, preserving out-of-bounds drags without Retina scaling.
  NSView* view = [window contentView];
  const NSPoint point = [view convertPoint:NSMakePoint(p.x, p.y) toView:nil];
  const auto type = input == Input::move ? NSEventTypeLeftMouseDragged :
                    input == Input::down ? NSEventTypeLeftMouseDown : NSEventTypeLeftMouseUp;
  NSEvent* event = [NSEvent mouseEventWithType:type location:point modifierFlags:0
                                     timestamp:[[NSProcessInfo processInfo] systemUptime]
                                  windowNumber:[window windowNumber] context:nil eventNumber:0
                                    clickCount:1 pressure:(input == Input::up ? 0.0F : 1.0F)];
  if ([event window] != window) return false;
  [NSApp postEvent:event atStart:NO];
  return true;
}

} // namespace dock_test
