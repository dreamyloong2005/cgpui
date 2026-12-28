#pragma once

#include "provider.hpp"
#include "dock_scene.hpp"
#include "cgpui/renderer/renderer_frame.hpp"

#include <string_view>

namespace lab::external {

struct Scenario {
  cgpui::Renderer& renderer;
  DockScene dock;
  bool show(const cgpui::NativePass::Handle& pass, unsigned number,
            bool visible = true, bool expand = false, bool capture = true);
  bool reject(const cgpui::NativePass::Handle& pass, std::string_view reason,
              const cgpui::NativePass::Handle& extra = {});
};

bool exercise(Scenario& scene, cgpui::Renderer& other, const std::shared_ptr<Counts>& counts);
#ifdef _WIN32
bool recover(cgpui::RendererBackend expected);
#endif

} // namespace lab::external
