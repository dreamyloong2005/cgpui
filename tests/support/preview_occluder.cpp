#include "preview_occluder.hpp"

#include <climits>
#include <cstdint>

namespace preview_layout {
namespace {
constexpr wchar_t name[] = L"CGPUIPreviewOccluder";
constexpr DWORD extended = WS_EX_NOACTIVATE | WS_EX_TOPMOST | WS_EX_TOOLWINDOW;

LRESULT CALLBACK occluder_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
  if (message == WM_MOUSEACTIVATE) return MA_NOACTIVATEANDEAT;
  if (message == WM_NCCREATE) {
    const auto owner = reinterpret_cast<const CREATESTRUCTW*>(lparam)->lpCreateParams;
    SetLastError(ERROR_SUCCESS);
    if (!owner || (!SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(owner)) &&
                   GetLastError() != ERROR_SUCCESS)) return FALSE;
  }
  // WM_PAINT uses the class brush. WM_CLOSE destroys only this popup;
  // WM_DESTROY must not terminate the preview host's message loop.
  return DefWindowProcW(hwnd, message, wparam, lparam);
}
} // namespace

Occluder::Occluder() noexcept = default;
Occluder::~Occluder() { close(); }

HWND Occluder::handle() const noexcept {
  // DefWindowProcW handles WM_CLOSE normally. A later window can have the
  // same handle, process, thread and class, but not our private instance tag.
  DWORD pid{};
  if (!hwnd_ || thread_ != GetCurrentThreadId() ||
      GetWindowThreadProcessId(hwnd_, &pid) != thread_ || pid != GetCurrentProcessId() ||
      GetClassLongPtrW(hwnd_, GCW_ATOM) != atom_ ||
      GetWindowLongPtrW(hwnd_, GWLP_USERDATA) != reinterpret_cast<LONG_PTR>(this)) return nullptr;
  return hwnd_;
}

void Occluder::close() noexcept {
  if (!atom_ || thread_ != GetCurrentThreadId()) return;
  if (const auto own = handle()) DestroyWindow(own);
  hwnd_ = nullptr;
  if (UnregisterClassW(name, instance_)) atom_ = 0;
}

bool Occluder::open(const RECT& bounds) noexcept {
  const auto width = std::int64_t{bounds.right} - bounds.left;
  const auto height = std::int64_t{bounds.bottom} - bounds.top;
  if (thread_ || width <= 0 || height <= 0 || width > INT_MAX || height > INT_MAX) return false;
  thread_ = GetCurrentThreadId();
  instance_ = GetModuleHandleW(nullptr);
  const auto brush = reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
  if (!instance_ || !brush) return false;
  const WNDCLASSEXW wc{.cbSize = sizeof(WNDCLASSEXW), .lpfnWndProc = occluder_proc,
      .hInstance = instance_, .hbrBackground = brush, .lpszClassName = name};
  atom_ = RegisterClassExW(&wc);
  if (!atom_) return false; // Never attach to a pre-existing class.
  bounds_ = bounds;
  hwnd_ = CreateWindowExW(extended, name, L"CGPUI preview occlusion test", WS_POPUP,
      bounds.left, bounds.top, static_cast<int>(width), static_cast<int>(height),
      nullptr, nullptr, instance_, this);
  if (handle() && SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, 0, 0,
          SWP_SHOWWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER) &&
      handle() && InvalidateRect(hwnd_, nullptr, TRUE) && UpdateWindow(hwnd_) && intact()) return true;
  close();
  return false;
}

bool Occluder::intact() const noexcept {
  const auto own = handle();
  if (!own || GetAncestor(own, GA_ROOT) != own || GetWindow(own, GW_OWNER) ||
      !IsWindowVisible(own) || !IsWindowEnabled(own) || IsIconic(own) || IsZoomed(own) ||
      GetActiveWindow() == own || GetFocus() == own || GetForegroundWindow() == own) return false;
  const auto ex = GetWindowLongPtrW(own, GWL_EXSTYLE);
  const auto style = GetWindowLongPtrW(own, GWL_STYLE);
  RECT outer{}, client{}, region{};
  POINT origin{};
  return (ex & extended) == extended &&
      !(ex & (WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOREDIRECTIONBITMAP)) &&
      (style & WS_POPUP) && !(style & (WS_CHILD | WS_CAPTION | WS_THICKFRAME)) &&
      GetWindowRgnBox(own, &region) == ERROR &&
      GetWindowRect(own, &outer) && EqualRect(&outer, &bounds_) &&
      GetClientRect(own, &client) && ClientToScreen(own, &origin) &&
      OffsetRect(&client, origin.x, origin.y) && EqualRect(&client, &bounds_);
}

} // namespace preview_layout
