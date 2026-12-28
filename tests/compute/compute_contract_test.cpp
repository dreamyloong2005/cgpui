#include "fixture.hpp"
#include "metal_fixture.hpp"
#include "../../src/renderer/compute_submission_internal.hpp"

#include <iostream>

#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using namespace compute_fixture;
  std::vector<std::uint32_t> values(ComputePass::max_inputs + 1, 42);
  ComputeDescriptor desc{.width = 33, .height = 32, .program = program(),
      .input = std::span{values}.first(65), .output_count = 17, .user = {11,22,33,44}};
  const auto copy = ComputePass::create(desc);
  CHECK(copy);
  values[0] = 99;
  desc.user[1] = 17;
  CHECK((*copy)->input.front() == 42 && (*copy)->user[1] == 22 && (*copy)->dispatches() == 0);
  CHECK(detail::ComputeSubmission::constants(**copy) ==
        std::array<std::uint32_t,8>{65,17,33,32,11,22,33,44});
  for (unsigned threads : {32, 64, 128}) {
    const auto metal = ComputeProgram::load(metal_package(threads));
    CHECK(metal);
    desc.program = *metal;
    desc.input = std::span{values}.first(threads + 1);
    const auto snapshot = ComputePass::create(desc);
    CHECK(snapshot && (*snapshot)->groups == 2 && (*snapshot)->dispatches() == 0);
    desc.program = program(threads);
    for (auto n : {1u, threads-1, threads, threads+1, 2*threads, 1003u, 524288u}) {
      desc.input = std::span{values}.first(n);
      const auto pass = ComputePass::create(desc);
      CHECK(pass && (*pass)->groups == (n + threads - 1) / threads);
    }
    desc.input = std::span{values}.first(524289);
    CHECK(bool(ComputePass::create(desc)) == (threads != 32));
    desc.input = std::span{values}.first(ComputePass::max_inputs);
    CHECK(bool(ComputePass::create(desc)) == (threads != 32));
  }
  auto invalid = [&](auto mutate) {
    auto bad = desc;
    mutate(bad);
    auto result = ComputePass::create(bad);
    return !result && result.error().code == ErrorCode::invalid_argument && !result.error().message.empty();
  };
  CHECK(invalid([](auto& d) { d.program.reset(); }));
  CHECK(invalid([&](auto& d) { d.input = values; }));
  CHECK(invalid([](auto& d) { d.input = {}; }));
  CHECK(invalid([](auto& d) { d.width = 0; }));
  CHECK(invalid([](auto& d) { d.height = 0; }));
  CHECK(invalid([](auto& d) { d.output_count = 0; }));
  CHECK(invalid([](auto& d) { d.output_count = d.width + 1; }));
  CHECK(invalid([](auto& d) { d.output_count = UINT32_MAX; }));
  CHECK(invalid([](auto& d) { d.width = 4097; }));
  CHECK(invalid([](auto& d) { d.height = 4097; }));
  CHECK(invalid([](auto& d) { d.width = 2048; d.height = 2049; }));
  desc.width = desc.output_count = 4096;
  desc.height = 1024;
  CHECK(ComputePass::create(desc));
  const auto unknown = ComputePass::support(RendererBackend::unknown);
  CHECK(!unknown && unknown.error().code == ErrorCode::unsupported_platform);
  const auto metal = ComputePass::support(RendererBackend::metal);
#if defined(__APPLE__) && TARGET_OS_OSX
  CHECK(metal);
#else
  CHECK(!metal && metal.error().code == ErrorCode::unsupported_platform);
#endif
#ifdef _WIN32
  CHECK(ComputePass::support(RendererBackend::dx12));
#else
  CHECK(!ComputePass::support(RendererBackend::dx12));
#endif
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
  CHECK(ComputePass::support(RendererBackend::vulkan));
#endif
  return 0;
}
