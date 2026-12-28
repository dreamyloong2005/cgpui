#include "panel_attempt.hpp"
#include "cgpui/ui/observation/attempt.hpp"

namespace inspector {
namespace {
// The final observation point is not an error code. In particular, an
// observation limit can discard the sample of a successful presentation.
const char* checkpoint(cgpui::AttemptStop stop) {
  using cgpui::AttemptStop;
  switch (stop) {
    case AttemptStop::before_stage: return "Last checkpoint: before staging";
    case AttemptStop::render: return "Last checkpoint: render";
    case AttemptStop::not_ready: return "Deferred: frame not ready";
    case AttemptStop::present: return "Last checkpoint: before present";
    case AttemptStop::after_present: return "Last checkpoint: after present";
    case AttemptStop::sample_limit: return "Presented: observation limit reached";
  }
  return "Last checkpoint: N/A";
}
} // namespace

std::pair<std::string, std::string> attempt_lines(const cgpui::MissedAttempt& attempt, std::uint64_t last) {
  using std::to_string;
  std::string detail = checkpoint(attempt.stop);
  if (attempt.dropped) detail += "    Earlier attempts lost: " + to_string(attempt.dropped);
  auto label = "Attempt " + to_string(attempt.attempt);
  if (last > attempt.attempt) label += " - " + to_string(last);
  return {label + "    Generation " + to_string(attempt.generation) +
          "    r" + to_string(attempt.revision), std::move(detail)};
}
} // namespace inspector
