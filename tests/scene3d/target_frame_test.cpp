#include "target_frame.hpp"

namespace {
using namespace cgpui;
using namespace lab::scene3d::probe;
using namespace std::chrono_literals;

struct Frame final : RenderFrame {
  void clear(Color) override {}
  void draw_rect(const SolidRect&) override {}
  Result<void> request_pixel_capture() override {
    return std::unexpected(Error{ErrorCode::frame_not_ready, "not a begin error"});
  }
  Result<void> present() override { return {}; }
};

struct Device final : Renderer {
  int calls = 0;
  Result<void> resize(Size, DpiScale) override { return {}; }
  Result<std::unique_ptr<RenderFrame>> begin_frame() override {
    ++calls;
    if (calls <= 2 || calls == 4)
      return std::unexpected(Error{ErrorCode::frame_not_ready, calls == 2 ? "image" : "fence"});
    if (calls == 6) return std::unexpected(Error{ErrorCode::frame_retry_required, "new chain"});
    return std::make_unique<Frame>();
  }
};
} // namespace

int main() {
  TargetAdmission wait;
  Device device;
  const TargetAdmission::Clock::time_point start{};
  if (wait.try_begin(device, false, start) || !wait.pending()) return 1;
  if (wait.try_begin(device, false, start + 2999ms) || !wait.pending()) return 2;
  const auto timeout = wait.try_begin(device, false, start + 3s);
  if (timeout || wait.pending() || timeout.error().message != "image" || device.calls != 2) return 3;
  if (!wait.try_begin(device, false, start + 4s) || wait.pending()) return 4;
  if (wait.try_begin(device, false, start + 5s) || !wait.pending()) return 5;
  const auto capture = wait.try_begin(device, true, start + 6s);
  if (capture || wait.pending() || capture.error().message != "not a begin error") return 6;
  const auto retry = wait.try_begin(device, false, start + 7s);
  if (retry || wait.pending() || retry.error().message != "new chain" || device.calls != 6) return 7;
  return 0;
}
