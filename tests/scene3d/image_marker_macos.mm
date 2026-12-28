#include "image_audit.hpp"

#import <Foundation/Foundation.h>
#import <objc/runtime.h>

@interface CgpuiSceneImageMarker : NSObject {
 @public
  std::shared_ptr<lab::scene3d::probe::RetireCount> counter;
}
@end

@implementation CgpuiSceneImageMarker
- (void)dealloc {
  if (counter) ++*counter;
}
@end

namespace lab::scene3d::probe {
bool mark_texture(void* borrowed, std::shared_ptr<RetireCount> retired) noexcept {
  static char key;
  id texture = (__bridge id)borrowed;
  // Replacing a live marker would report a retirement before the texture died.
  if (objc_getAssociatedObject(texture, &key)) return false;
  CgpuiSceneImageMarker* marker = [CgpuiSceneImageMarker new];
  if (!marker) return false;
  marker->counter = retired;
  objc_setAssociatedObject(texture, &key, marker, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
  return objc_getAssociatedObject(texture, &key) == marker;
}
} // namespace lab::scene3d::probe
