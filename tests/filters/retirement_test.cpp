#include "retirement.hpp"

namespace {
using namespace cgpui::detail;

bool sequence(bool alias) {
  lab::filters::Retirement audit;
  auto* hook = FilterImageObserver::current;
  if (!hook) return false;
  hook->input_staged(140);
  hook->input_staged(4);
  if (!audit.staged("unit", 2, 144) || audit.staged("wrong", 1, 144) || audit.staged("padding", 2, 512))
    return false;
  hook->vulkan_memory(FilterImage::source, 1, true);
  hook->vulkan_memory(FilterImage::scratch, alias ? 1 : 2, true);
  hook->vulkan_memory(FilterImage::source, 1, false);
  hook->vulkan_memory(FilterImage::output, 1, true); // recycled allocation after retirement
  hook->vulkan_memory(FilterImage::scratch, 2, false);
  hook->vulkan_memory(FilterImage::output, 1, false);
  if (audit.drained("first") != !alias) return false;
  return !audit.drained("no-new-work");
}

using Counter = std::shared_ptr<std::atomic<std::uint64_t>>;
bool attach(void* borrowed, Counter counter) noexcept {
  auto& slot = *static_cast<Counter*>(borrowed);
  if (slot) return false;
  slot = counter;
  return true;
}

bool marked(bool alias) {
  Counter source, scratch, output;
  using Audit = cgpui_test::AttachmentAudit<FilterImageObserver, FilterImage, 3>;
  Audit audit("filter", {"source", "scratch", "output"}, attach);
  auto* hook = FilterImageObserver::current;
  if (!hook) return false;
  hook->native_texture(FilterImage::source, &source);
  hook->native_texture(FilterImage::scratch, &scratch);
  hook->native_texture(FilterImage::output, &output);
  if (!audit.stable(1) || !source || !scratch || !output) return false;
  if (alias) hook->native_texture(FilterImage::output, &source);
  ++*source;
  if (*scratch || *output) return false;
  ++*scratch;
  ++*output;
  return audit.drained("marked") == !alias;
}
} // namespace

int main() {
#if defined(__APPLE__)
  if (!lab::filters::check_texture_marker()) return 2;
#endif
  return sequence(false) && sequence(true) && marked(false) && marked(true) &&
         !FilterImageObserver::current ? 0 : 1;
}
