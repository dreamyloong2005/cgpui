// Standalone S6 probe. The callbacks borrow only the current command stream.
#include "probe.hpp"
#include "probe_window.hpp"
#include "../support/frame_pool.hpp"
#include "../support/frame_wait_test_support.hpp"
#ifdef _WIN32
#include "../support/win32_desktop_test_support.hpp"
#elif defined(__APPLE__)
#include "probe_completion.hpp"
#include "../scene3d/image_audit.hpp"
#include "../support/native_probe_loop.hpp"
#endif

#include <chrono>
#include <iostream>
#include <string_view>
#include <thread>

namespace {
using namespace cgpui;

bool ok(const auto& result) {
  if (!result) std::cerr << result.error().message << '\n';
  return bool(result);
}

bool released(const std::weak_ptr<lab::native::Pattern>& payload) {
#if defined(__APPLE__)
  // A completion handler can release its last pin on another thread.
  using namespace std::chrono_literals;
  const auto deadline = std::chrono::steady_clock::now() + 2s;
  while (!payload.expired() && std::chrono::steady_clock::now() < deadline) std::this_thread::sleep_for(2ms);
#endif
  return payload.expired();
}

bool close_with_pending_pass(lab::native::Owner& owner, const lab::native::Job& job) {
  auto frame = cgpui_test::wait_for_test_frame(*owner.renderer, {std::this_thread::get_id(), true});
  if (!frame || !*frame || !lab::native::compose(**frame, std::span{&job, 1}, false)) return false;
  const auto previous = job.state->calls;
  // The borrowed surface remains alive. A frame may outlive the renderer
  // facade, but it must not extend an S6 callback's device binding.
  owner.renderer.reset();
  if (!job.pass->expired()) return false;
  const auto result = (*frame)->present();
  if (result || result.error().code != ErrorCode::invalid_argument || job.state->calls != previous) return false;
  std::cout << "native.orphan expired=1 callbacks=0\n";
  return true;
}

int run(RendererBackend expected, bool software) {
  using namespace lab::native;
  auto app = create_platform_application();
  if (!ok(app) || !*app) return 5;
#if defined(__APPLE__)
  native_probe::guard_probe_exit();
  CompletionAudit completion;
  Retirement audit{"native", {"output"}, lab::scene3d::probe::mark_texture};
#else
  Retirement audit{"native", {"output"}};
#endif
  Job old;
  {
    Owner second;
    {
      Owner first;
      if (!first.open(**app, expected, software, true)) return 6;
      if (!sequence(*first.renderer, first.window->state().framebuffer_size, audit, old)) return 7;
      if (!second.open(**app, expected, software, false) || !first.same_adapter(second)) return 8;
      if (!reject(*second.renderer, std::span{&old,1}, "foreign-device") || old.pass->expired()) return 9;
      if (!cgpui_test::with_frame_pool([&] { return close_with_pending_pass(first, old); })) return 15;
    }
    if (!audit.drained("closed") || !old.pass->expired()) return 10;
    if (!reject(*second.renderer, std::span{&old,1}, "expired") || old.state->calls != 16) return 11;
#if defined(__APPLE__)
    const auto first_id = old.state->registry_id;
#endif
    const std::weak_ptr<Pattern> stale = old.state;
    old = {};
    if (!released(stale)) return 12;
    auto fresh = make(expected, 2);
    if (!fresh.pass || !submit(*second.renderer, std::span{&fresh,1}, true, 1, true)) return 13;
    if (!submit(*second.renderer, std::span{&fresh,1}, false)) return 16;
#if defined(__APPLE__)
    // Adapter names alone cannot distinguish two GPUs of the same model.
    if (!first_id || fresh.state->registry_id != first_id) return 21;
    std::cout << "native.registry first=" << first_id << " second=" << fresh.state->registry_id << '\n';
#endif
    const std::weak_ptr<Pattern> pending = fresh.state;
    fresh = {};
    // No readback and no application pin: the backend retains the payload
    // until its frame fence. An empty safe frame then drops the last pin.
    if (pending.expired()) return 17;
    if (!clear_frame(*second.renderer, expected == RendererBackend::metal)) return 18;
    if (!released(pending)) return 19;
  }
  if (!audit.drained("reopened")) return 14;
#if defined(__APPLE__)
  if (!completion.completed()) return 20;
#endif
  std::cout << "S6 native: callbacks, UI composition, budgets, device affinity and retirement passed\n";
  return 0;
}
} // namespace

int main(int argc, char** argv) {
  using namespace cgpui;
  const bool software = argc == 3 && std::string_view(argv[2]) == "--allow-software";
  const bool recover = argc == 3 && std::string_view(argv[2]) == "--recovery";
  const std::string_view name = argc == 2 || software || recover ? argv[1] : "";
  const auto expected = name == "dx12" ? RendererBackend::dx12 :
                        name == "vulkan" ? RendererBackend::vulkan :
                        name == "metal" && argc == 2 ? RendererBackend::metal : RendererBackend::unknown;
  if (expected == RendererBackend::unknown) {
    std::cerr << "Expected lab_native_probe dx12|vulkan [--allow-software|--recovery] or lab_native_probe metal\n";
    return 2;
  }
  if (!ok(NativePass::support(expected))) return 3;
#ifdef _WIN32
  cgpui_test::Win32DesktopTestLease desktop{cgpui_test::DesktopTestAccess::try_exclusive};
  if (!desktop.ready()) return 6;
  if (recover) return lab::native::recovery(expected) ? 0 : 4;
#else
  if (recover) return 4;
#endif
  return cgpui_test::with_frame_pool([&] { return run(expected, software); });
}
