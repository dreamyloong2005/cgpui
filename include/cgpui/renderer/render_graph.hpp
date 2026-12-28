#pragma once

#include "cgpui/renderer/mesh_pass.hpp"

#include <optional>

namespace cgpui {
namespace detail { struct GraphState; }

// An image name belongs to one recording, not to a device or an ImageAssetId.
class GraphImage final {
 public:
  GraphImage() = default;
  [[nodiscard]] bool expired() const noexcept;

 private:
  friend struct detail::GraphState;
  friend class GraphEncoder;
  friend class RenderGraph;
  std::weak_ptr<detail::GraphState> owner_;
  std::size_t index_ = 0;
};

struct GraphPass {
  GraphImage output;
  std::optional<GraphImage> input; // one same-extent sampled image, or no read
};

// Exactly one command per declared output. Repeating the resource names
// here checks actual access against the declaration, including aliases.
class GraphEncoder final {
 public:
  [[nodiscard]] Result<void> dispatch(GraphImage output, std::shared_ptr<const ComputePass> pass);
  [[nodiscard]] Result<void> filter(GraphImage output, std::shared_ptr<const ImageFilter> pass);
  [[nodiscard]] Result<void> draw(GraphImage output, MeshPass::Handle pass);
  [[nodiscard]] Result<void> draw(GraphImage output, GraphImage input, const MeshDescriptor& desc);

 private:
  friend class RenderGraph;
  explicit GraphEncoder(GraphImage target);
  GraphImage target_;
};

// Single-threaded S5 recorder. Producers can be declared after consumers.
// Successful compilation expires all names and encoders. Only immutable
// CPU snapshots escape; submit one or more with PaintList::draw_mesh.
class RenderGraph final {
 public:
  static constexpr std::size_t max_images = 8;
  RenderGraph();
  RenderGraph(const RenderGraph&) = delete;
  RenderGraph& operator=(const RenderGraph&) = delete;

  [[nodiscard]] static Result<MeshProgram::Handle> load_mesh(std::span<const std::byte> package);
  [[nodiscard]] Result<GraphImage> image();
  [[nodiscard]] Result<GraphEncoder> declare_pass(GraphPass pass);
  [[nodiscard]] Result<std::vector<MeshPass::Handle>> compile(std::span<const GraphImage> outputs);
  [[nodiscard]] Result<MeshPass::Handle> compile(GraphImage output);
  void reset();

 private:
  std::shared_ptr<detail::GraphState> state_;
};

} // namespace cgpui
