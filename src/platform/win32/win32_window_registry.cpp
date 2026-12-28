#include "win32_window_registry_internal.hpp"
#include "win32_window_internal.hpp"

#include <algorithm>

namespace cgpui {

void Win32WindowRegistry::prune() {
  std::erase_if(windows_, [](const auto& weak) {
    const auto registration = weak.lock();
    return !registration || registration->window == nullptr;
  });
}

void Win32WindowRegistry::add(Win32Window& window) {
  if (window.registration_) window.registration_->window = nullptr;
  prune();
  window.registration_ = std::make_shared<Win32WindowRegistration>(
      Win32WindowRegistration{.window = &window});
  windows_.push_back(window.registration_);
}

void Win32WindowRegistry::visit(const std::function<void(Win32Window*)>& callback) {
  prune();
  const auto snapshot = windows_;
  for (const auto& weak : snapshot) {
    const auto registration = weak.lock();
    if (registration && registration->window != nullptr) {
      callback(registration->window);
    }
  }
}

void Win32WindowRegistry::paint_pending_peer(HWND painted) {
  // A newly invalidated front window can win every generated WM_PAINT.
  // Give at most one other dirty surface a turn before the next wake.
  if (!painted || windows_.size() < 2) return;
  const auto handle = [](const auto& weak) -> HWND {
    const auto entry = weak.lock();
    return entry && entry->window ? entry->window->hwnd_ : nullptr;
  };
  if (std::ranges::none_of(windows_, [&](const auto& weak) { return handle(weak) == painted; })) return;
  for (std::size_t i = 0; i < windows_.size(); ++i) {
    const auto index = (next_paint_ + i) % windows_.size();
    const HWND hwnd = handle(windows_[index]);
    if (!hwnd || hwnd == painted || !IsWindowVisible(hwnd) || IsIconic(hwnd) ||
        !GetUpdateRect(hwnd, nullptr, FALSE)) continue;
    next_paint_ = index + 1;
    // This can destroy either window or reallocate the registry. Retain no
    // iterator, and let Win32 issue WM_PAINT only for the actual dirty region.
    UpdateWindow(hwnd);
    return;
  }
}

} // namespace cgpui
