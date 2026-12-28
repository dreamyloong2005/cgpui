#include "graph_internal.hpp"

#include <utility>

namespace cgpui {
using detail::invalid_graph;

RenderGraph::RenderGraph() : state_(std::make_shared<detail::GraphState>()) {}
void RenderGraph::reset() { state_ = std::make_shared<detail::GraphState>(); }

Result<MeshProgram::Handle> RenderGraph::load_mesh(std::span<const std::byte> package) {
  return MeshProgram::load_impl(package, true);
}

Result<GraphImage> RenderGraph::image() {
  if (state_->size == max_images) return invalid_graph("S5 image limit exceeded");
  GraphImage name;
  name.owner_ = state_;
  name.index_ = state_->size++;
  return name;
}

Result<GraphEncoder> RenderGraph::declare_pass(GraphPass pass) {
  if (!state_->owns(pass.output) || (pass.input && !state_->owns(*pass.input)))
    return invalid_graph("S5 expired or foreign image");
  auto& slot = state_->slots[pass.output.index_];
  if (slot.declared) return invalid_graph("S5 image already has a writer");
  if (pass.input) {
    if (pass.input->index_ == pass.output.index_) return invalid_graph("S5 read/write alias");
    slot.input = pass.input->index_;
  }
  slot.declared = true;
  return GraphEncoder(std::move(pass.output));
}

Result<std::vector<MeshPass::Handle>> RenderGraph::compile(std::span<const GraphImage> outputs) {
  // Validate the entire graph before moving any recorded geometry. Resolve
  // shared producers once, even when UI presentation order is reversed.
  const auto order = state_->order(outputs);
  if (!order) return std::unexpected(order.error());
  std::array<MeshPass::Handle, max_images> resolved;
  for (auto i : std::span{order->slots}.first(order->size)) {
    auto& slot = state_->slots[i];
    if (auto* standalone = std::get_if<MeshPass::Handle>(&slot.command)) {
      resolved[i] = *standalone;
    } else if (auto* mesh = std::get_if<detail::MeshSnapshot>(&slot.command)) {
      const auto parent = *slot.input;
      auto& source = state_->slots[parent].command;
      if (auto* compute = std::get_if<std::shared_ptr<const ComputePass>>(&source)) mesh->compute = *compute;
      else if (auto* filter = std::get_if<std::shared_ptr<const ImageFilter>>(&source)) mesh->filter = *filter;
      else mesh->mesh = resolved[parent];
      resolved[i] = MeshPass::Handle(new MeshPass(std::move(*mesh)));
    }
  }
  std::vector<MeshPass::Handle> result;
  result.reserve(outputs.size());
  for (const auto& output : outputs) result.push_back(resolved[output.index_]);
  reset();
  return result;
}

Result<MeshPass::Handle> RenderGraph::compile(GraphImage output) {
  auto result = compile(std::span{&output, 1});
  if (!result) return std::unexpected(result.error());
  return std::move(result->front());
}

} // namespace cgpui
