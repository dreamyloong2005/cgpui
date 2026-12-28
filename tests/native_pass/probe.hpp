#pragma once

#include "cgpui/renderer/native_pass.hpp"
#include "cgpui/renderer/renderer_frame.hpp"
#include "../../src/renderer/native_image_observer_internal.hpp"
#include "../support/attachment_audit.hpp"

#include <cstdint>
#include <memory>
#include <span>

namespace lab::native {

using Retirement = cgpui_test::AttachmentAudit<cgpui::detail::NativeImageObserver, cgpui::detail::NativeImage, 1>;

struct Pattern {
  unsigned phase = 0, calls = 0;
  bool valid = true;
#if defined(__APPLE__)
  std::uint64_t registry_id = 0;
#endif
};
struct Job {
  cgpui::NativePass::Handle pass;
  std::shared_ptr<Pattern> state;
};

Job make(cgpui::RendererBackend backend, unsigned phase, unsigned extent = 32);
#if defined(__APPLE__)
Job make_metal_job(unsigned phase, unsigned extent);
#endif
bool compose(cgpui::RenderFrame& frame, std::span<const Job> jobs, bool upload);
bool clear_frame(cgpui::Renderer& renderer, bool capture);
bool submit(cgpui::Renderer& renderer, std::span<const Job> jobs, bool capture,
            unsigned scale = 1, bool upload = false, const Job* clipped = nullptr);
bool reject(cgpui::Renderer& renderer, std::span<const Job> jobs, std::string_view reason);
bool sequence(cgpui::Renderer& renderer, cgpui::Size size, Retirement& audit, Job& retained);
#ifdef _WIN32
bool recovery(cgpui::RendererBackend expected);
#endif

} // namespace lab::native
