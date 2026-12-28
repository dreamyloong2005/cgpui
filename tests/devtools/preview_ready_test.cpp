#include "../../examples/inspector/preview_ready.hpp"

#include <type_traits>

int main() {
  using namespace cgpui;
  using Ready = inspector::PreviewReady;
  static_assert(!std::is_copy_constructible_v<Ready> && !std::is_move_constructible_v<Ready>);
  Ready startup;
  if (startup.poll(X11SurfaceHandle{}, X11SurfaceHandle{}) != Ready::Status::ready ||
      startup.poll(Win32SurfaceHandle{}, Win32SurfaceHandle{}) != Ready::Status::ready ||
      startup.poll(MetalSurfaceHandle{}, MetalSurfaceHandle{}) != Ready::Status::ready) return 1;
  // No fake handle may reach a native call. Only a real pair on one display
  // can start Wayland pacing (covered by --probe-disconnect).
  int display, other, root, child;
  const WaylandSurfaceHandle a{&display, &root};
  if (startup.poll(a, X11SurfaceHandle{}) != Ready::Status::failed ||
      startup.poll(X11SurfaceHandle{}, a) != Ready::Status::failed ||
      startup.poll(a, a) != Ready::Status::failed ||
      startup.poll(a, WaylandSurfaceHandle{&other, &child}) != Ready::Status::failed ||
      startup.poll(a, WaylandSurfaceHandle{&display, nullptr}) != Ready::Status::failed ||
      startup.poll(WaylandSurfaceHandle{}, WaylandSurfaceHandle{}) != Ready::Status::failed) return 2;
  startup.cancel_pending();
  startup.cancel_pending();
  return startup.poll(X11SurfaceHandle{}, X11SurfaceHandle{}) == Ready::Status::ready ? 0 : 3;
}
