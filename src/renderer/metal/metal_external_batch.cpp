#include "metal_external_batch_internal.hpp"
#include "../external_submission_internal.hpp"

#include <utility>

namespace cgpui::detail {

Result<void> MetalExternalBatch::collect(void* device, std::span<const NativePass::Handle> passes) {
  imports = {};
  if (!device || passes.size() > imports.size())
    return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid Metal external image batch"});
  // The caller binds the complete, deduplicated set before polling any source.
  for (std::size_t i = 0; i < passes.size(); ++i) {
    const auto& pass = *passes[i];
    if (!ExternalSubmission::external(pass)) continue;
    auto image = ExternalSubmission::acquire(pass, MetalImageRequest{device, pass.width, pass.height});
    if (auto ok = ExternalSubmission::validate(image); !ok) return ok;
    if (image.texture) {
      for (const auto& prior : std::span{imports}.first(i))
        if (prior && prior->texture == image.texture)
          return std::unexpected(Error{ErrorCode::invalid_argument, "Duplicate Metal external image"});
    }
    imports[i] = std::move(image);
  }
  return {};
}

Result<void> MetalExternalBatch::poll(Counter counter) {
  for (auto& image : imports) {
    if (!image || !image->texture) continue;
    if (image->event) {
      const auto reached = counter(image->event);
      if (reached == UINT64_MAX)
        return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid Metal external image event value"});
      if (reached < image->value) image.emplace();
    } else if (ExternalSubmission::waiting(*image)) {
      image.emplace();
    }
  }
  return {};
}

} // namespace cgpui::detail
