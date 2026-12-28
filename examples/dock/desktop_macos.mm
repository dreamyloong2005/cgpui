#include "desktop.hpp"

#import <AppKit/AppKit.h>
#import <QuartzCore/CAMetalLayer.h>

namespace lab::dock {
using namespace cgpui;
namespace {

NSWindow* window_for(const Desktop::Record& record) {
  const auto handle = record.window->native_surface();
  const auto* metal = std::get_if<MetalSurfaceHandle>(&handle);
  if (!metal || !metal->layer) return nil;
  CAMetalLayer* layer = (__bridge CAMetalLayer*)metal->layer;
  for (NSWindow* window in [NSApp windows])
    if ([[window contentView] layer] == layer) return window;
  return nil;
}

// AppKit uses global points with a bottom-left origin. Flip once about
// the top of the primary display; other displays may have negative origins.
CGFloat top() { return NSMaxY([[[NSScreen screens] firstObject] frame]); }

Rect logical(NSRect rect) {
  return {{static_cast<float>(NSMinX(rect)), static_cast<float>(top() - NSMaxY(rect))},
          {static_cast<float>(NSWidth(rect)), static_cast<float>(NSHeight(rect))}};
}

std::vector<DockDisplay> outputs() {
  std::vector<DockDisplay> list;
  for (NSScreen* screen in [NSScreen screens])
    list.push_back({logical([screen visibleFrame]), 1, static_cast<float>([screen backingScaleFactor])});
  return list;
}

NSRect outer(Rect bounds, NSWindowStyleMask style) {
  const NSRect content = NSMakeRect(0, 0, bounds.size.width, bounds.size.height);
  NSRect frame = [NSWindow frameRectForContentRect:content styleMask:style];
  frame.origin = NSMakePoint(bounds.origin.x, top() - bounds.origin.y - NSHeight(frame));
  return frame;
}

class CocoaDesktop final : public Desktop {
 public:
  System system(const Record& r) const override {
    return window_for(r) ? System::cocoa : System::unavailable;
  }

  std::vector<DockDisplay> displays(const Record&) const override { return outputs(); }

  std::optional<Frame> frame(const Record& r) const override {
    NSWindow* w = window_for(r);
    if (!w || [w isMiniaturized]) return {};
    NSView* view = [w contentView];
    NSRect base = [view convertRect:[view bounds] toView:nil];
    const Rect client = logical([w convertRectToScreen:base]);
    const auto frame = logical([w frame]);
    // The runtime has already divided incoming framebuffer coordinates
    // by backingScaleFactor. Do not apply the Retina scale twice.
    return Frame{{frame.origin, client.size},
                 {frame.size.width - client.size.width, frame.size.height - client.size.height},
                 {client.origin, 1}, static_cast<std::uintptr_t>([w windowNumber])};
  }

  std::uintptr_t hit(const Record&, Point p) const override {
    const NSPoint point = NSMakePoint(p.x, top() - p.y);
    return static_cast<std::uintptr_t>([NSWindow windowNumberAtPoint:point belowWindowWithWindowNumber:0]);
  }

  void prepare(WindowOptions& options, Rect bounds, const Record* main) const override {
    if (!main) bounds = constrain_dock_frame(bounds, {}, outputs());
    constexpr NSUInteger style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
        NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;
    const auto content = [NSWindow contentRectForFrameRect:outer(bounds, style) styleMask:style];
    options.size(bounds.size);
    options.descriptor.position = Point{static_cast<float>(NSMinX(content)),
                                        static_cast<float>(NSMinY(content))};
  }

  bool apply(const Record& record, Rect bounds) const override {
    NSWindow* window = window_for(record);
    if (!window) return false;
    [window setFrame:outer(bounds, [window styleMask]) display:YES];
    return true;
  }
};

} // namespace

const Desktop& native_desktop() {
  static CocoaDesktop desktop;
  return desktop;
}

} // namespace lab::dock
