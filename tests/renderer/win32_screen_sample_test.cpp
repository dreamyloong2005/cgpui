#include "win32_screen_sample_support.hpp"

#include <sstream>
#include <string>

namespace {
using namespace cgpui_test;

// No desktop or renderer: inject only the three GDI calls for one sample.
struct FakeScreen {
  bool available = true;
  COLORREF pixel = RGB(255, 255, 255);
  unsigned acquired{}, reads{}, releases{};
  bool valid = true;

  ScreenSample poll() {
    const auto token = reinterpret_cast<HDC>(this);
    return read_screen_sample({568, 208},
        [&](HWND window) {
          ++acquired;
          valid &= !window;
          return available ? token : nullptr;
        },
        [&](HDC dc, int x, int y) {
          ++reads;
          valid &= dc == token && x == 568 && y == 208;
          return pixel;
        },
        [&](HWND window, HDC dc) {
          ++releases;
          valid &= !window && dc == token;
        });
  }
};

std::string printed(const ScreenSample& sample) {
  std::ostringstream out;
  out << sample;
  return out.str();
}
} // namespace

int main() {
  constexpr ScreenColor white{255, 255, 255}, green{0, 255, 0};
  FakeScreen missing{.available = false};
  const auto unavailable = missing.poll();
  if (!missing.valid || missing.acquired != 1 || missing.reads || missing.releases ||
      unavailable || matches_screen_sample(unavailable, white) ||
      printed(unavailable) != "GetDC(nullptr) failed") return 1;

  FakeScreen screen{.pixel = CLR_INVALID};
  const auto invalid = screen.poll();
  if (invalid || matches_screen_sample(invalid, white) ||
      printed(invalid) != "GetPixel returned CLR_INVALID" ||
      screen.reads != 1 || screen.releases != 1) return 2;
  screen.pixel = RGB(255, 255, 255);
  const auto actual_white = screen.poll();
  if (!matches_screen_sample(actual_white, white) || matches_screen_sample(actual_white, green) ||
      printed(actual_white) != "255 255 255") return 3;

  for (const auto color : {ScreenColor{255, 0, 0}, green, ScreenColor{}, ScreenColor{128, 127, 0}}) {
    screen.pixel = RGB(color.r, color.g, color.b);
    if (!matches_screen_sample(screen.poll(), color)) return 4;
  }
  screen.pixel = RGB(12, 243, 12);
  if (!matches_screen_sample(screen.poll(), green)) return 5;
  for (const auto outside : {RGB(13, 255, 0), RGB(0, 242, 0), RGB(0, 255, 13)}) {
    screen.pixel = outside;
    if (matches_screen_sample(screen.poll(), green)) return 6;
  }
  return screen.valid && screen.acquired == screen.reads && screen.reads == screen.releases ? 0 : 7;
}
