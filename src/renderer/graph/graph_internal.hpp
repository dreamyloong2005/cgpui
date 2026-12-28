#pragma once

#include "cgpui/renderer/render_graph.hpp"
#include "../mesh/mesh_snapshot_internal.hpp"

#include <variant>

namespace cgpui::detail {

using GraphCommand = std::variant<std::monostate, std::shared_ptr<const ComputePass>,
                                  std::shared_ptr<const ImageFilter>, MeshPass::Handle, MeshSnapshot>;
struct GraphSlot {
  bool declared = false;
  std::optional<std::size_t> input;
  GraphCommand command;
};

struct GraphOrder {
  std::array<std::size_t, RenderGraph::max_images> slots{};
  std::size_t size = 0;
};

struct GraphState {
  std::array<GraphSlot, RenderGraph::max_images> slots;
  std::size_t size = 0;

  bool owns(const GraphImage& image) const;
  Result<GraphSlot*> writable(const GraphImage& target, const GraphImage& output,
                              const GraphImage* input);
  Result<GraphOrder> order(std::span<const GraphImage> outputs) const;
};

std::unexpected<Error> invalid_graph(const char* reason);

} // namespace cgpui::detail
