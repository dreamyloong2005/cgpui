#include "caption_surface.hpp"
#include "caption_transitions.hpp"

#import <AppKit/AppKit.h>
#import <QuartzCore/CAMetalLayer.h>

namespace lab::media::probe {

// AppKit changes the style mask and size before the Spaces animation
// finishes. Do not send Escape while the first transition is in flight.
struct CaptionSurface::Window {
  NSWindow* owner = nil;
  id entered = nil, exited = nil;
  CaptionTransitions transitions;

  ~Window() {
    auto* center = [NSNotificationCenter defaultCenter];
    if (entered) [center removeObserver:entered];
    if (exited) [center removeObserver:exited];
  }
};

bool CaptionSurface::observe_window(cgpui::MetalSurfaceHandle surface) {
  if (![NSThread isMainThread] || !surface.layer) return false;
  CAMetalLayer* layer = (__bridge CAMetalLayer*)surface.layer;
  if (window_) return window_->transitions.valid() && [[window_->owner contentView] layer] == layer;
  for (NSWindow* candidate in [NSApp windows]) {
    if ([[candidate contentView] layer] != layer) continue;
    if (([candidate styleMask] & NSWindowStyleMaskFullScreen) || [candidate isMiniaturized]) return false;
    window_ = std::make_shared<Window>();
    window_->owner = candidate;
    const std::weak_ptr<Window> weak = window_;
    auto* center = [NSNotificationCenter defaultCenter];
    window_->entered = [center addObserverForName:NSWindowDidEnterFullScreenNotification
        object:candidate queue:nil usingBlock:^(NSNotification*) {
          if (auto window = weak.lock()) window->transitions.completed(true);
        }];
    window_->exited = [center addObserverForName:NSWindowDidExitFullScreenNotification
        object:candidate queue:nil usingBlock:^(NSNotification*) {
          if (auto window = weak.lock()) window->transitions.completed(false);
        }];
    return window_->entered && window_->exited;
  }
  return false;
}

bool CaptionSurface::request(bool fullscreen) {
  return window_ && window_->transitions.request(fullscreen);
}

bool CaptionSurface::settled(bool fullscreen) const {
  if (!window_ || !window_->transitions.settled(fullscreen)) return false;
  NSWindow* window = window_->owner;
  return [window isVisible] && ![window isMiniaturized] &&
         bool([window styleMask] & NSWindowStyleMaskFullScreen) == fullscreen;
}

} // namespace lab::media::probe
