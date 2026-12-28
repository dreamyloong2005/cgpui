#include "manual_snapshot.hpp"

#include "../../examples/dock/workspace.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <optional>
#include <sstream>

namespace dock_test {
namespace {
using namespace cgpui;
using lab::dock::Workspace;

const WindowRuntimeRecord* live(const Workspace& workspace, WindowRuntimeId id) {
  if (!workspace.runtime || !id.value) return nullptr;
  const auto* record = workspace.runtime->window_runtime_record(id);
  return record && record->runtime_id == id && record->active && record->window ? record : nullptr;
}

bool positive(float n) { return std::isfinite(n) && n > 0; }

bool usable(Rect area) {
  return std::isfinite(area.origin.x) && std::isfinite(area.origin.y) &&
         positive(area.size.width) && positive(area.size.height);
}

void rect(std::ostream& out, Rect area) {
  out << '[' << area.origin.x << ',' << area.origin.y << ','
      << area.size.width << ',' << area.size.height << ']';
}

void displays(std::ostream& out, const Workspace& workspace) {
  const auto root = workspace.windows.find(dock_main);
  if (root == workspace.windows.end()) return;
  const auto* main = live(workspace, root->second);
  if (!main || !workspace.native_drop_available()) return;
  const auto outputs = workspace.desktop().ordered_displays(*main);
  bool first = true;
  for (const auto& d : outputs) {
    if (!first) out << ',';
    first = false;
    out << "{\"work\":";
    rect(out, d.work);
    out << ",\"units\":" << d.units_per_pixel << ",\"scale\":" << d.backing_scale << '}';
  }
}

const char* state_name(lab::dock::Desktop::DisplayState state) {
  using State = PlatformWindowDisplayState;
  if (state == State::normal) return R"("normal")";
  if (state == State::minimized) return R"("minimized")";
  if (state == State::maximized) return R"("maximized")";
  if (state == State::fullscreen) return R"("fullscreen")";
  return "null";
}

void windows(std::ostream& out, const Workspace& workspace, const FrameObserver& observer) {
  using Target = lab::dock::PlacementTarget;
  bool first = true;
  for (const auto& [id, runtime] : workspace.windows) {
    if (!first) out << ',';
    first = false;
    const auto* record = live(workspace, runtime);
    const auto sample = record ? observer.latest(runtime) : nullptr;
    const bool presented = sample && sample->key.window == runtime;
    out << "{\"id\":" << id << ",\"runtime\":" << runtime.value
        << ",\"active\":" << (record != nullptr) << ",\"scale\":";
    if (presented && positive(sample->scale.value)) out << sample->scale.value;
    else out << "null";
    out << ",\"bounds\":";
    const bool observable = record && workspace.native_drop_available();
    const auto frame = observable ? workspace.desktop().frame(*record) : std::nullopt;
    if (frame && usable(frame->bounds)) rect(out, frame->bounds);
    else out << "null";
    const auto pending = observable ? workspace.pending_placement(id, runtime) : std::nullopt;
    out << R"(,"display_state":)" << (observable ? state_name(workspace.desktop().display_state(*record)) : "null")
        << R"(,"placement":)" << (pending == Target::fit ? R"("fit")" :
                                  pending == Target::restore ? R"("restore")" : "null");
    const auto capture = record ? record->window->pointer_capture_state() : PlatformPointerCaptureState{};
    out << ",\"platform_capture\":";
    if (record && capture.supported) out << capture.captured;
    else out << "null";
    out << ",\"focused\":" << (record && record->input.focused)
        << ",\"captured\":" << (record && record->input.pointer_captured)
        << ",\"dragging\":" << (record && record->input.dragging)
        << ",\"presented\":" << presented << '}';
  }
}
} // namespace

std::string manual_snapshot(const lab::dock::Workspace& workspace,
                            const cgpui::FrameObserver& observer) {
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << std::boolalpha << std::setprecision(std::numeric_limits<float>::max_digits10);
  out << "{\"displays\":[";
  displays(out, workspace);
  out << "],\"windows\":[";
  windows(out, workspace, observer);
  const auto& layout = workspace.session.layout();
  const bool valid = layout.valid();
  out << "],\"layout_valid\":" << valid
      << ",\"panel_window\":" << (valid ? layout.window_of(layout.group_of(3)) : 0);
  const auto doc = workspace.documents.find(3);
  if (doc == workspace.documents.end()) out << ",\"undo\":null,\"document_bytes\":null";
  else out << ",\"undo\":" << doc->second.can_undo()
           << ",\"document_bytes\":" << doc->second.text().size();
  out << ",\"preview\":";
  if (workspace.preview) out << workspace.preview->window; // 0 means detach.
  else out << "null";
  out << ",\"generation\":" << workspace.generation
      << ",\"revision\":" << workspace.session.revision();
  if (workspace.runtime) {
    const auto diagnostics = workspace.runtime->diagnostics_snapshot();
    out << ",\"records\":" << diagnostics.runtime_window_record_count
        << ",\"subscriptions\":" << diagnostics.connected_subscription_count;
  } else out << ",\"records\":null,\"subscriptions\":null";
  out << '}';
  return out.str();
}

} // namespace dock_test
