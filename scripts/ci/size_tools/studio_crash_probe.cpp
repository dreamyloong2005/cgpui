// Opt-in B2 diagnostic, not a normal test or a production exception handler.
#include "studio_crash_unwind.hpp"

#include "cgpui/dock/host.hpp"
#include "cgpui/ui/paint.hpp"

#include <string_view>
#include <windows.h>

namespace studio_crash {
namespace {
unsigned painted = 0;
volatile bool armed = false;
} // namespace

__declspec(noinline) void raise_controlled() {
  RaiseException(probe_exception_code, EXCEPTION_NONCONTINUABLE, 0, nullptr);
  armed = false; // A returned call is a failed trial. Preserve the call frame.
}

__declspec(noinline) void paint_panel(cgpui::PaintList& list, cgpui::PanelId panel, cgpui::Rect area) {
  if (panel != 1 || area.size.width <= 0 || area.size.height <= 0) return;
  const auto before = list.commands().size();
  list.fill_rect(area, {0.2F, 0.3F, 0.4F, 1.0F});
  if (list.commands().size() != before + 1 ||
      list.commands().back().kind != cgpui::PaintCommandKind::solid_rect) return;
  if (armed && painted == 1) raise_controlled();
  ++painted;
}
} // namespace studio_crash

int main(int argc, char** argv) {
  using namespace studio_crash;
  if (argc != 1 && (argc != 2 || std::string_view(argv[1]) != "--controlled-exception")) return 2;
  if (argc == 2) {
    wchar_t value[2]{};
    if (GetEnvironmentVariableW(L"CGPUI_STUDIO_CRASH_PROBE", value, 2) != 1 || value[0] != L'1')
      return 3;
  }
  SetErrorMode(GetErrorMode() | SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
  cgpui::DockSession session({{1, "Probe"}});
  cgpui::DockHost host(session);
  const auto theme = cgpui::workbench_theme({});
  host.layout({{}, {800, 480}}, {}, theme);
  if (host.panes().size() != 1 || host.panes().front().active != 1) return 4;
  const cgpui::DockPainter callback = paint_panel;
  cgpui::PaintList list;
  host.paint(list, theme, callback);
  if (painted != 1 || list.commands().empty()) return 5;
  if (argc == 1) {
    DWORD written{};
    return WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), "dock=ok\n", 8, &written, nullptr) && written == 8 ? 0 : 6;
  }
  list.clear();
  if (!install_filter()) return 7;
  armed = true;
  host.paint(list, theme, callback);
  return 8;
}
