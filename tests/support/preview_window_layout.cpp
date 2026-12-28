#include "preview_window_layout.hpp"
#include "cgpui/platform/platform_window.hpp"
#include "preview_occluder.hpp"

#include <initializer_list>
#include <variant>
#include <dwmapi.h>

// Only the temporary Win32 reload host links this file. The UI thread
// places its own windows once; a later disturbance invalidates the run.
namespace preview_layout {
const char* failure = "geometry";
namespace detail {
bool reject(const char* cause) noexcept {
  failure = cause;
  return false;
}

struct Window {
  HWND hwnd{};
  RECT outer{}, client{};
  UINT dpi{};
};

struct Layout {
  Window a{}, b{};
  HMONITOR monitor{};
  RECT work{};
  bool covered{};
  Occluder* mask{};
  Window front{};
};
Layout pinned{};

HWND handle(const cgpui::WindowRuntime& runtime, cgpui::WindowRuntimeId id) {
  const auto* record = runtime.window_runtime_record(id);
  if (!record || !record->active || !record->window) return nullptr;
  const auto surface = record->window->native_surface();
  const auto* native = std::get_if<cgpui::Win32SurfaceHandle>(&surface);
  return native && !native->composition ? static_cast<HWND>(native->hwnd) : nullptr;
}

bool cloak_is(HWND hwnd, bool expected) noexcept {
  DWORD flags{};
  return SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &flags, sizeof(flags))) &&
         (flags != 0) == expected;
}

bool read(Window& window) noexcept {
  const auto hwnd = window.hwnd;
  DWORD pid{};
  POINT origin{};
  if (!hwnd || GetWindowThreadProcessId(hwnd, &pid) != GetCurrentThreadId() ||
      pid != GetCurrentProcessId() || GetAncestor(hwnd, GA_ROOT) != hwnd ||
      !IsWindowVisible(hwnd) || IsIconic(hwnd) || IsZoomed(hwnd) || !cloak_is(hwnd, false) ||
      (GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & (WS_EX_LAYERED | WS_EX_TRANSPARENT)) ||
      !GetWindowRect(hwnd, &window.outer) || !GetClientRect(hwnd, &window.client) ||
      IsRectEmpty(&window.client) || !ClientToScreen(hwnd, &origin)) return false;
  window.dpi = GetDpiForWindow(hwnd);
  return window.dpi && OffsetRect(&window.client, origin.x, origin.y);
}

bool unchanged(const Window& expected) noexcept {
  Window now{expected.hwnd};
  return read(now) && now.dpi == expected.dpi && EqualRect(&now.outer, &expected.outer) &&
         EqualRect(&now.client, &expected.client);
}

bool exposed(const Window& window, HWND middle = nullptr, HWND top = nullptr) noexcept {
  // Reject even a narrow overlap between hit-test samples. Consider only
  // windows higher in Z order; bound the walk in case that order changes.
  const HWND expected = top ? top : window.hwnd;
  HWND above = window.hwnd;
  for (unsigned left = 256; (above = GetWindow(above, GW_HWNDPREV)); --left) {
    if (!left) return reject("z-order");
    if (!IsWindowVisible(above) || IsIconic(above)) continue;
    RECT rect{}, overlap{};
    if (!GetWindowRect(above, &rect)) return reject("z-order");
    if (!IntersectRect(&overlap, &rect, &window.client) || cloak_is(above, true)) continue;
    if (!middle || above != middle) return reject("overlap");
    middle = top;
    top = nullptr;
  }
  if (middle) return reject("z-order");
  const auto& r = window.client;
  for (LONG y : {1L, 5L, 9L}) {
    for (LONG x : {1L, 5L, 9L}) {
      const POINT point{r.left + (r.right - r.left) * x / 10, r.top + (r.bottom - r.top) * y / 10};
      if (WindowFromPoint(point) != expected) return reject("hit");
    }
  }
  return true;
}

bool move(Window& window, LONG x, LONG y) noexcept {
  const auto dx = x - window.outer.left, dy = y - window.outer.top;
  // Only the explicitly requested trial pins its own temporary HWNDs. Do not
  // activate them or shuffle the user's applications to obtain visibility.
  return unchanged(window) && OffsetRect(&window.outer, dx, dy) && OffsetRect(&window.client, dx, dy) &&
         SetWindowPos(window.hwnd, HWND_TOPMOST, x, y, 0, 0,
                      SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}
} // namespace detail

bool matches(unsigned& occluder_checks) noexcept {
  const auto& p = detail::pinned;
  MONITORINFO info{sizeof(info)};
  if (!p.monitor || !GetMonitorInfoW(p.monitor, &info) || !EqualRect(&info.rcWork, &p.work) ||
      !detail::unchanged(p.a)) return false;
  if (!p.b.hwnd) return detail::exposed(p.a);
  if (!detail::unchanged(p.b)) return false;
  if (p.mask) {
    // Nine hits on the mask alone do not establish which of A and B is above
    // the other. From A, the only overlapping windows above must be B then mask.
    if (!p.mask->intact() || p.mask->handle() != p.front.hwnd || !detail::unchanged(p.front))
      return detail::reject("occluder");
    if (!detail::exposed(p.front) || !detail::exposed(p.a, p.b.hwnd, p.front.hwnd)) return false;
    ++occluder_checks;
    return true;
  }
  if (!detail::exposed(p.b)) return false;
  // In covered mode every point sampled on B is the same screen point on A.
  return p.covered ? EqualRect(&p.a.client, &p.b.client) != FALSE : detail::exposed(p.a);
}

bool place(const cgpui::WindowRuntime& runtime, cgpui::WindowRuntimeId b, bool covered, bool upper, Occluder* mask) {
  const auto children = runtime.app_opened_windows();
  const bool pair = b.value != 0;
  if ((mask && !covered) || detail::pinned.monitor || (!pair && (covered || !children.empty())) ||
      (pair && (children.size() != 1 || children.front().runtime_id != b))) return false;
  detail::Layout p{};
  p.covered = covered;
  p.a.hwnd = detail::handle(runtime, runtime.root_window_runtime_id());
  if (!detail::read(p.a)) return false;
  const LONG width = p.a.outer.right - p.a.outer.left, height = p.a.outer.bottom - p.a.outer.top;
  if (pair) {
    p.b.hwnd = detail::handle(runtime, b);
    if (p.a.hwnd == p.b.hwnd || !detail::read(p.b) || p.b.dpi != p.a.dpi ||
        p.b.outer.right - p.b.outer.left != width || p.b.outer.bottom - p.b.outer.top != height)
      return false;
  }
  p.monitor = MonitorFromWindow(p.a.hwnd, MONITOR_DEFAULTTONULL);
  MONITORINFO info{sizeof(info)};
  if (!p.monitor || !GetMonitorInfoW(p.monitor, &info)) return false;
  p.work = info.rcWork;
  const LONG offset = pair && !covered ? width + 24 : 0;
  const LONG spare_x = p.work.right - p.work.left - width - offset;
  const LONG spare_y = p.work.bottom - p.work.top - height;
  if (spare_x < 0 || spare_y < 0) return false;
  const LONG x = p.work.left + (spare_x >= 16 ? 16 : 0);
  const LONG padding = spare_y >= 16 ? 16 : 0;
  const LONG y = p.work.top + (upper ? padding : spare_y - padding);
  if (!detail::move(p.a, x, y) || (pair && !detail::move(p.b, x + offset, y))) return false;
  if (mask) {
    if (!EqualRect(&p.a.outer, &p.b.outer) || !EqualRect(&p.a.client, &p.b.client) ||
        !mask->open(p.a.outer)) return detail::reject("occluder");
    p.mask = mask;
    p.front.hwnd = mask->handle();
    if (!detail::read(p.front) || p.front.dpi != p.a.dpi ||
        !EqualRect(&p.front.client, &p.a.outer)) return detail::reject("occluder");
  }
  detail::pinned = p;
  unsigned handshake = 0;
  return matches(handshake);
}
} // namespace preview_layout
