#include "../support/win32_desktop_test_support.hpp"

#include <chrono>
#include <future>

int main() {
  using namespace cgpui_test;
  // The owner may queue behind unrelated tests. The contender must finish
  // while the owner is still alive. On failure release it before joining.
  std::future<bool> contender;
  {
    Win32DesktopTestLease owner;
    if (!owner.ready()) return 1;
    {
      Win32DesktopTestLease outer{DesktopTestAccess::try_exclusive};
      Win32DesktopTestLease nested;
      if (!outer.ready() || !nested.ready()) return 2;
    }
    contender = std::async(std::launch::async, [] {
      Win32DesktopTestLease optional{DesktopTestAccess::none};
      Win32DesktopTestLease benchmark{DesktopTestAccess::try_exclusive};
      return optional.ready() && !benchmark.ready();
    });
    if (contender.wait_for(std::chrono::seconds(5)) != std::future_status::ready) return 3;
    if (!contender.get()) return 4;
  }
  // A different thread must be able to acquire after the outermost release.
  return std::async(std::launch::async, [] { return Win32DesktopTestLease{}.ready(); }).get() ? 0 : 5;
}
