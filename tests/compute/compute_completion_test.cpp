// CPU-only callbacks exercise failure and lifetime handling, never a GPU verdict.
#include "completion.hpp"

#include <array>
#include <thread>

namespace {
using namespace std::chrono_literals;
using lab::compute::CompletionAudit;
using Observer = cgpui::detail::ComputeCompletionObserver;
using Reports = std::array<Observer::Report, 23>;

enum class Fault { none, missing_batch, extra_batch, capture_order, boundary_order };

Reports record(Fault fault = Fault::none) {
  Reports reports;
  auto* observer = Observer::current;
  for (unsigned i = 0; i < reports.size(); ++i) {
    if (fault == Fault::missing_batch && i == 13) continue;
    bool captured = i < 6 || i >= 18;
    if (fault == Fault::capture_order && (i == 5 || i == 6)) captured = !captured;
    const unsigned boundary = fault == Fault::boundary_order ? 20 : 21;
    reports[i] = observer->record(i == boundary ? 1 : 4, captured);
  }
  if (fault == Fault::extra_batch) observer->record(4, false)(true);
  return reports;
}

bool late_and_duplicate() {
  CompletionAudit audit;
  auto reports = record();
  // Complete out of order. The last captured frame must not hide the missing
  // callback of an uncaptured one, even when the rest of the sequence is done.
  for (auto it = reports.rbegin(); it != reports.rend(); ++it)
    if (&*it != &reports[13]) (*it)(true);
  if (audit.completed(0ms)) return false;
  std::thread worker([finish = reports[13]] { finish(true); });
  const bool completed = audit.completed();
  worker.join();
  reports[13](true);
  return completed && !audit.completed(0ms);
}

bool failed(unsigned index) {
  CompletionAudit audit;
  const auto reports = record();
  for (unsigned i = 0; i < reports.size(); ++i) reports[i](i != index);
  if (audit.completed(0ms)) return false;
  reports[index](true);
  return !audit.completed(0ms);
}

bool bad_shape(Fault fault) {
  CompletionAudit audit;
  for (const auto& finish : record(fault)) if (finish) finish(true);
  return !audit.completed(0ms);
}

bool after_teardown() {
  Observer::Report late;
  {
    CompletionAudit audit;
    late = Observer::current->record(4, false);
  }
  if (Observer::current) return false;
  CompletionAudit next;
  for (const auto& finish : record()) finish(true);
  late(false); // Must own only the old batch's status, not either observer.
  return next.completed(0ms);
}
} // namespace

int main() {
  if (Observer::current || !late_and_duplicate() || !after_teardown()) return 1;
  for (unsigned i : {0u, 6u, 17u, 21u, 22u}) if (!failed(i)) return 2;
  for (auto fault : {Fault::missing_batch, Fault::extra_batch, Fault::capture_order, Fault::boundary_order})
    if (!bad_shape(fault)) return 3;
  return Observer::current ? 4 : 0;
}
