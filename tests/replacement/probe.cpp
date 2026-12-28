#include "module.hpp"
#include "../../examples/component_lab/progress.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <iostream>

namespace {
using namespace replacement;
using cgpui::FrameObserver;
using cgpui::TestApp;
using cgpui::WindowOptions;

std::int32_t coarse(std::int32_t value) noexcept {
  return value < 0 ? 0 : value >= 50 ? 100 : value + 50;
}

bool run() {
  const auto pid = process_id();
  TestApp app;
  auto window = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::Progress>());
  FrameObserver observer(app);
  auto& scene = *window.root_view_as<lab::Progress>();
  Slot slot({progress_abi, 1, coarse});
  const auto advance = [&] {
    const auto input = scene.percent();
    scene.set_percent(slot.acquire().next(input));
    window.draw_frame();
    std::cout << "pid=" << process_id() << " rev=" << slot.revision()
              << " input=" << input << " output=" << scene.percent() << '\n' << std::flush;
    return observer.latest(window);
  };
  const auto before = advance();
  if (!before || before->nodes.at(2).value != "75%") return false;
  // Do not even load the candidate until the original function has run.
  auto candidate = load_fixture();
  if (!candidate || candidate->revision != 2) {
    std::cerr << "Expected trusted progress-logic v2 beside tests-replacement\n";
    return false;
  }
  {
    auto callback = [pin = slot.acquire()] { return pin.next(25); };
    if (slot.replace(*candidate) != Result::busy || callback() != 75) return false;
  }
  if (slot.replace({progress_abi + 1, 2, coarse}) != Result::incompatible ||
      slot.revision() != 1 || slot.replace(std::move(*candidate)) != Result::installed) return false;
  if (slot.acquire().next(25) != 30 || slot.acquire().next(99) != 100) return false;
  const auto after = advance();
  if (!after || after->nodes.at(2).value != "80%" || after->key.window != before->key.window ||
      after->key.present_sequence <= before->key.present_sequence ||
      after->nodes.at(2).element_id != before->nodes.at(2).element_id ||
      process_id() != pid || slot.replace({progress_abi, 1, coarse}) != Result::stale) return false;
  std::cout << "progress.next compare25=75/30 busy=refused abi=refused rollback=refused same_element=1 TestApp=1\n";
  return true;
}
} // namespace

int main(int argc, char** argv) {
  if (argc != 2 || std::string_view(argv[1]) != "--probe") {
    std::cerr << "Usage: lab_replacement_probe --probe (trusted local build only)\n";
    return 2;
  }
  return run() ? 0 : 1;
}
