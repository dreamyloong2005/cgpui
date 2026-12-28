#include "panel_async.hpp"
#include "panel_dispatch.hpp"
#include "cgpui/ui/observation/invalidation.hpp"

namespace inspector {
namespace {

const char* source(cgpui::AsyncOrigin origin) {
  using cgpui::AsyncOrigin;
  switch (origin) {
    case AsyncOrigin::deferred: return "Deferred";
    case AsyncOrigin::timer: return "Timer";
    case AsyncOrigin::task: return "Task";
    case AsyncOrigin::io: return "I/O";
    case AsyncOrigin::entity: return "Entity";
    case AsyncOrigin::animation: return "Animation";
  }
  return "Unknown source";
}

} // namespace

std::pair<std::string, std::string> async_lines(const cgpui::AsyncInvalidation& request) {
  using std::to_string;
  std::string label = source(request.origin);
  if (request.source_id) label += " #" + to_string(request.source_id);
  label += "    Callback #" + to_string(request.invocation);
  auto detail = std::string("Requested: ") + invalidation_label(request.invalidation) +
                "    r" + to_string(request.revision);
  if (request.dropped) detail += "    Earlier requests lost: " + to_string(request.dropped);
  return {std::move(label), std::move(detail)};
}
} // namespace inspector
