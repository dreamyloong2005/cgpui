// Synthetic completion signals only, never native Metal evidence.
#include "../compute/completion.hpp"

#include <chrono>

namespace {
using namespace std::chrono_literals;
using lab::compute::CompletionAudit;
using Observer = cgpui::detail::ComputeCompletionObserver;
using enum CompletionAudit::Workload;

enum class Fault { none, missing, failed, unexpected_job, mixed_order };

bool accepted(Fault fault) {
  CompletionAudit audit{graph};
  for (unsigned i = 0; i < 20; ++i) {
    bool readback = i < 4 || i >= 16;
    if (fault == Fault::mixed_order && (i == 3 || i == 4)) readback = !readback;
    const auto finish = Observer::current->record(fault == Fault::unexpected_job && i == 9 ? 2 : 1, readback);
    if (fault != Fault::missing || i != 8) finish(fault != Fault::failed || i != 12);
  }
  return audit.completed(0ms);
}
} // namespace

int main() {
  if (!accepted(Fault::none)) return 1;
  for (auto fault : {Fault::missing, Fault::failed, Fault::unexpected_job, Fault::mixed_order})
    if (accepted(fault)) return 2;
  CompletionAudit audit{rejected_graph};
  if (!audit.completed(0ms)) return 3;
  Observer::current->record(1, true)(true);
  return audit.completed(0ms) ? 4 : 0;
}
