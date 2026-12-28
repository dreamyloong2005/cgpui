// SDK-independent callback audit only. No command buffers or GPU are involved.
#include "probe_completion.hpp"

#include <thread>
#include <vector>

namespace {
using namespace std::chrono_literals;
using lab::external::metal::CompletionAudit;
using Observer = cgpui::detail::MetalExternalObserver;

enum class Fault { none, missing, extra, capture_order, image_counts };

auto record(bool queue, Fault fault = Fault::none) {
  std::vector<Observer::Report> reports;
  for (unsigned i = 0; i < (queue ? 2u : 20u); ++i) {
    if (fault == Fault::missing && i == 1) continue;
    bool captured = queue ? i == 0 : (i <= 4 || i == 17);
    // Keep totals unchanged but move a capture or an image between batches.
    if (fault == Fault::capture_order && (queue ? i <= 1 : (i == 16 || i == 17))) captured = !captured;
    unsigned images = fault == Fault::image_counts && i < 2 ? 2 * i : 1;
    reports.push_back(Observer::current->record(images, captured));
  }
  if (fault == Fault::extra) Observer::current->record(0, true)(true);
  return reports;
}

bool asynchronous(bool queue) {
  CompletionAudit audit(queue);
  auto reports = record(queue);
  for (auto it = reports.rbegin(); it != reports.rend() - 1; ++it) (*it)(true);
  if (audit.completed(0ms)) return false;
  std::thread worker([finish = reports.front()] { finish(true); });
  const bool finished = audit.completed();
  worker.join();
  reports.back()(true);
  return finished && !audit.completed(0ms);
}

bool after_teardown() {
  Observer::Report late;
  {
    CompletionAudit first(false);
    late = Observer::current->record(1, true);
  }
  if (Observer::current) return false;
  CompletionAudit second(true);
  for (auto& finish : record(true)) finish(true);
  late(false);
  return second.completed(0ms);
}
} // namespace

int main() {
  if (Observer::current || !after_teardown()) return 1;
  for (bool queue : {false, true}) {
    if (!asynchronous(queue)) return 2;
    for (auto fault : {Fault::missing, Fault::extra, Fault::capture_order, Fault::image_counts}) {
      CompletionAudit audit(queue);
      for (auto& finish : record(queue, fault)) finish(true);
      if (audit.completed(0ms)) return 3;
    }
    for (bool captured : {false, true}) {
      CompletionAudit audit(queue);
      auto reports = record(queue);
      const auto failed = captured ? 0u : reports.size() - 1;
      for (unsigned i = 0; i < reports.size(); ++i) reports[i](i != failed);
      if (audit.completed(0ms)) return 4;
      reports[failed](true);
      if (audit.completed(0ms)) return 5;
    }
  }
  return Observer::current ? 6 : 0;
}
