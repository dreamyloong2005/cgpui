#include "graph_internal.hpp"

#include <utility>

namespace cgpui {
using detail::invalid_graph;

std::unexpected<Error> detail::invalid_graph(const char* reason) {
  return std::unexpected(Error{ErrorCode::invalid_argument, reason});
}

bool GraphImage::expired() const noexcept { return owner_.expired(); }
bool detail::GraphState::owns(const GraphImage& image) const {
  return image.index_ < size && image.owner_.lock().get() == this;
}

GraphEncoder::GraphEncoder(GraphImage target) : target_(std::move(target)) {}

Result<detail::GraphSlot*> detail::GraphState::writable(const GraphImage& target, const GraphImage& output,
                                                       const GraphImage* input) {
  if (!owns(target) || !owns(output) || (input && !owns(*input)))
    return invalid_graph("S5 expired or foreign image");
  auto& slot = slots[target.index_];
  if (target.index_ != output.index_ || !slot.declared)
    return invalid_graph("S5 undeclared write");
  if (slot.input.has_value() != bool(input) || (input && *slot.input != input->index_))
    return invalid_graph("S5 undeclared read or missing input");
  if (!std::holds_alternative<std::monostate>(slot.command))
    return invalid_graph("S5 output already recorded");
  return &slot;
}

Result<void> GraphEncoder::dispatch(GraphImage output, std::shared_ptr<const ComputePass> pass) {
  auto state = target_.owner_.lock();
  if (!state || !pass) return invalid_graph("S5 expired encoder or missing compute pass");
  auto slot = state->writable(target_, output, nullptr);
  if (!slot) return std::unexpected(slot.error());
  (*slot)->command = std::move(pass);
  return {};
}

Result<void> GraphEncoder::filter(GraphImage output, std::shared_ptr<const ImageFilter> pass) {
  auto state = target_.owner_.lock();
  if (!state || !pass) return invalid_graph("S5 expired encoder or missing filter");
  auto slot = state->writable(target_, output, nullptr);
  if (!slot) return std::unexpected(slot.error());
  (*slot)->command = std::move(pass);
  return {};
}

Result<void> GraphEncoder::draw(GraphImage output, MeshPass::Handle pass) {
  auto state = target_.owner_.lock();
  if (!state || !pass || pass->sampled())
    return invalid_graph("S5 standalone draw requires an S3 snapshot and a live encoder");
  auto slot = state->writable(target_, output, nullptr);
  if (!slot) return std::unexpected(slot.error());
  (*slot)->command = std::move(pass);
  return {};
}

Result<void> GraphEncoder::draw(GraphImage output, GraphImage input, const MeshDescriptor& desc) {
  auto state = target_.owner_.lock();
  if (!state) return invalid_graph("S5 expired encoder");
  auto slot = state->writable(target_, output, &input);
  if (!slot) return std::unexpected(slot.error());
  auto snapshot = detail::MeshSnapshot::capture(desc, true);
  if (!snapshot) return std::unexpected(snapshot.error());
  (*slot)->command = std::move(*snapshot);
  return {};
}

} // namespace cgpui
