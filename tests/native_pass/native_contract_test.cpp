#include "test_adapter.hpp"

#ifdef _WIN32
#include "cgpui/renderer/native_dx12.hpp"
#endif

#include <limits>

namespace {
using namespace cgpui;
void record(const native_test::Context&, void*) noexcept {}
bool rejects(NativePassDescriptor desc) {
  auto pass = native_test::make_pass(desc, {}, record);
  return !pass && pass.error().code == ErrorCode::invalid_argument;
}
} // namespace

int main() {
  if (NativePass::support(RendererBackend::unknown)) return 1;
  const auto metal = NativePass::support(RendererBackend::metal);
#if defined(__APPLE__) && TARGET_OS_OSX
  if (!metal || NativePass::support(RendererBackend::dx12) || NativePass::support(RendererBackend::vulkan)) return 7;
#else
  if (metal || metal.error().code != ErrorCode::unsupported_platform) return 7;
#endif
  if (!rejects({0,1}) || !rejects({1,0}) || !rejects({4097,1}) || !rejects({1,4097}) ||
      !rejects({2048,2049}) || !rejects({std::numeric_limits<std::uint32_t>::max(), 2}) ||
      !rejects({1,1,static_cast<ImageFormat>(999)}) ||
      !rejects({.width = 1, .height = 1, .sync = NativeSync::external_wait}) ||
      !rejects({.width = 1, .height = 1, .sync = static_cast<NativeSync>(999)}) ||
      native_test::make_pass({1,1}, {}, nullptr)) return 2;
  auto pass = native_test::make_pass({4096,1024}, {}, record);
  if (!pass || (*pass)->width != 4096 || (*pass)->height != 1024 ||
      (*pass)->backend != native_test::backend || (*pass)->expired()) return 3;
#ifdef _WIN32
  auto recorder = [](const Dx12NativeContext&, void*) noexcept {};
  if (!NativePass::support(RendererBackend::dx12) || !NativePass::support(RendererBackend::vulkan) ||
      make_dx12_native_pass({2,1}, {}, nullptr) ||
      make_dx12_native_pass({2,1,ImageFormat::rgba8_unorm,NativeSync::external_wait}, {}, recorder)) return 4;
  auto dx = make_dx12_native_pass({1,1}, {}, recorder);
  if (!dx || (*dx)->backend != RendererBackend::dx12) return 5;
#elif defined(__linux__) && !defined(__ANDROID__)
  if (NativePass::support(RendererBackend::dx12) || !NativePass::support(RendererBackend::vulkan)) return 6;
#endif
  return 0;
}
