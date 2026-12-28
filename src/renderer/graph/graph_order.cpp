#include "graph_internal.hpp"
#include "../compute_submission_internal.hpp"
#include "../filter_submission_internal.hpp"
#include "../mesh_submission_internal.hpp"

#include <algorithm>

namespace cgpui::detail {
namespace {
struct Extent {
  std::uint32_t width, height;
  bool operator==(const Extent&) const = default;
};

struct Limits {
  std::size_t meshes = 0, computes = 0, filters = 0;
  std::uint64_t mesh_pixels = 0, compute_pixels = 0, filter_pixels = 0, inputs = 0;

  Result<Extent> charge(const GraphCommand& command) {
    if (auto* compute = std::get_if<ComputePass::Handle>(&command)) {
      const auto& pass = **compute;
      inputs += pass.input.size();
      compute_pixels += std::uint64_t(pass.width) * pass.height;
      if (++computes > max_frame_computes || compute_pixels > max_compute_pixels || inputs > max_compute_inputs)
        return invalid_graph("S5 compute budget exceeded");
      return Extent{pass.width, pass.height};
    }
    if (auto* filter = std::get_if<ImageFilter::Handle>(&command)) {
      const auto& pass = **filter;
      filter_pixels += std::uint64_t(pass.width) * pass.height;
      if (++filters > max_frame_filters || filter_pixels > max_filter_pixels)
        return invalid_graph("S5 filter budget exceeded");
      return Extent{pass.width, pass.height};
    }
    Extent extent{};
    if (auto* mesh = std::get_if<MeshPass::Handle>(&command)) extent = {(*mesh)->width, (*mesh)->height};
    else if (auto* sampled = std::get_if<MeshSnapshot>(&command)) extent = {sampled->info.width, sampled->info.height};
    else return invalid_graph("S5 missing writer or command");
    mesh_pixels += std::uint64_t(extent.width) * extent.height;
    if (++meshes > max_frame_meshes || mesh_pixels > max_mesh_pixels)
      return invalid_graph("S5 mesh budget exceeded");
    return extent;
  }
};

enum class Mark { fresh, visiting, done };

struct Traversal {
  const GraphState& graph;
  GraphOrder order;
  Limits limits;
  std::array<Mark, RenderGraph::max_images> marks{};
  std::array<Extent, RenderGraph::max_images> extents{};

  Result<void> visit(std::size_t i) {
    if (marks[i] == Mark::done) return {};
    if (marks[i] == Mark::visiting) return invalid_graph("S5 cyclic dependency");
    marks[i] = Mark::visiting;
    const auto& slot = graph.slots[i];
    if (slot.input) {
      if (auto ok = visit(*slot.input); !ok) return ok;
    }
    auto extent = limits.charge(slot.command);
    if (!extent) return std::unexpected(extent.error());
    if (slot.input && extents[*slot.input] != *extent)
      return invalid_graph("S5 input and mesh extents must match");
    extents[i] = *extent;
    marks[i] = Mark::done;
    order.slots[order.size++] = i;
    return {};
  }
};
} // namespace

Result<GraphOrder> GraphState::order(std::span<const GraphImage> outputs) const {
  if (outputs.empty() || outputs.size() > max_frame_meshes) return invalid_graph("S5 expects 1..4 mesh outputs");
  Traversal traversal{*this};
  std::array<bool, RenderGraph::max_images> exported{};
  for (const auto& output : outputs) {
    if (!owns(output)) return invalid_graph("S5 expired or foreign export");
    const auto i = output.index_;
    if (exported[i]) return invalid_graph("S5 duplicate export");
    exported[i] = true;
    if (auto ok = traversal.visit(i); !ok) return std::unexpected(ok.error());
    const auto& command = slots[i].command;
    if (!std::holds_alternative<MeshSnapshot>(command) && !std::holds_alternative<MeshPass::Handle>(command))
      return invalid_graph("S5 UI exports require mesh outputs");
  }
  if (traversal.order.size != size) return invalid_graph("S5 unreferenced image");
  return traversal.order;
}

} // namespace cgpui::detail
