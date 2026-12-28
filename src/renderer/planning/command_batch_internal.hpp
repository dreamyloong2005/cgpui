#pragma once

#include "cgpui/renderer/renderer_commands.hpp"

namespace cgpui {

// Shared by full reports and backends which only need ordered batch diagnostics.
void renderer_plan_append_command_batch(
    std::vector<RendererCommandBatch>& batches,
    RendererCommandBatchKey key,
    std::size_t command_index);

} // namespace cgpui
