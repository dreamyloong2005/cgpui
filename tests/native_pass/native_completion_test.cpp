// Synthetic callback signals exercise the audit, not the Metal backend.
#include "probe_completion.hpp"

#include <array>
#include <thread>

namespace {
using namespace std::chrono_literals;
using lab::native::CompletionAudit;
using Observer = cgpui::detail::NativeCompletionObserver;
using Reports = std::array<Observer::Report, 18>;

enum class Fault { none, missing, extra, capture_order, callback_order };

Reports record(Fault fault = Fault::none) {
  Reports reports;
  for (unsigned i = 0; i < reports.size(); ++i) {
    if (fault == Fault::missing && i == 5) continue;
    bool captured = i == 0 || i == 1 || i == 14 || i == 15 || i == 16;
    unsigned callbacks = i < 16 ? 4 : 1;
    // Keep the totals unchanged: swapping two captured batches or two
    // capture flags must still fail, even across the window boundary.
    if (fault == Fault::capture_order && (i == 13 || i == 14)) captured = !captured;
    if (fault == Fault::callback_order && (i == 15 || i == 16)) callbacks = 5 - callbacks;
    reports[i] = Observer::current->record(callbacks, captured);
  }
  if (fault == Fault::extra) Observer::current->record(0, true)(true);
  return reports;
}

bool late_and_duplicate() {
  CompletionAudit audit;
  auto reports = record();
  for (auto it = reports.rbegin(); it != reports.rend(); ++it)
    if (&*it != &reports.back()) (*it)(true);
  if (audit.completed(0ms)) return false;
  std::thread worker([finish = reports.back()] { finish(true); });
  const bool finished = audit.completed();
  worker.join();
  reports.back()(true);
  return finished && !audit.completed(0ms);
}

bool after_teardown() {
  Observer::Report late;
  {
    CompletionAudit audit;
    late = Observer::current->record(4, true);
  }
  if (Observer::current) return false;
  CompletionAudit second;
  for (auto& finish : record()) finish(true);
  late(false);
  return second.completed(0ms);
}
} // namespace

int main() {
  if (Observer::current || !late_and_duplicate() || !after_teardown()) return 1;
  for (auto fault : {Fault::missing, Fault::extra, Fault::capture_order, Fault::callback_order}) {
    CompletionAudit audit;
    for (auto& finish : record(fault)) if (finish) finish(true);
    if (audit.completed(0ms)) return 2;
  }
  for (unsigned failed : {0u, 4u, 15u, 16u, 17u}) {
    CompletionAudit audit;
    auto reports = record();
    for (unsigned i = 0; i < reports.size(); ++i) reports[i](i != failed);
    if (audit.completed(0ms)) return 3;
    reports[failed](true);
    if (audit.completed(0ms)) return 4;
  }
  return Observer::current ? 5 : 0;
}
