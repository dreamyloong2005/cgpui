#include "pressure.hpp"
#include "../scene3d/heap_probe.hpp"

#include <iostream>

namespace lab::external {

// Keep the same device and window between batches. Neither the extra
// checkpoints nor the repeated pixel controls belong in timing reports.
bool retention_run(std::unique_ptr<cgpui::Renderer>& renderer, PressureMode mode,
                   const cgpui::RendererBackendInfo& info) {
#if defined(__linux__) && !defined(__ANDROID__)
  scene3d::probe::HeapProbe heap;
  if (!heap.supported()) return false;
#endif
  constexpr unsigned batches = 6;
  for (unsigned i = 1; i <= batches; ++i) {
    std::cout << "retention.batch index=" << i << '\n';
    if (!pressure_run(*renderer, mode, info)) return false;
#if defined(__linux__) && !defined(__ANDROID__)
    if (!heap.drained(std::cout, i)) return false;
#endif
  }
  renderer.reset();
  if (!pressure_memory("closed", 300, info)) return false;
#if defined(__linux__) && !defined(__ANDROID__)
  if (!heap.closed(std::cout, batches)) return false;
#endif
  std::cout << "retention.end batches=" << batches << std::endl;
  return bool(std::cout);
}

} // namespace lab::external
