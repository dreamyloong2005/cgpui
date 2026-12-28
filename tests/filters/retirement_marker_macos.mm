#include "retirement.hpp"
#include "../scene3d/image_audit.hpp"

#import <Foundation/Foundation.h>

namespace lab::filters {

// Only tests Objective-C association ownership; no GPU or window required.
bool check_texture_marker() {
  using namespace cgpui::detail;
  Retirement audit;
  auto* hook = FilterImageObserver::current;
  if (!hook) return false;
  auto duplicate = std::make_shared<lab::scene3d::probe::RetireCount>();
  @autoreleasepool {
    // Bridge casts do not retain the objects. Keep all three alive until
    // the end of this scope, including under ARC release-time optimisation.
    __attribute__((objc_precise_lifetime)) NSObject* source = [NSObject new];
    __attribute__((objc_precise_lifetime)) NSObject* scratch = [NSObject new];
    __attribute__((objc_precise_lifetime)) NSObject* output = [NSObject new];
    hook->native_texture(FilterImage::source, (__bridge void*)source);
    hook->native_texture(FilterImage::scratch, (__bridge void*)scratch);
    hook->native_texture(FilterImage::output, (__bridge void*)output);
    if (!audit.stable(1) || lab::scene3d::probe::mark_texture((__bridge void*)source, duplicate))
      return false;
  }
  return audit.drained("objc") && !duplicate->load();
}

} // namespace lab::filters
