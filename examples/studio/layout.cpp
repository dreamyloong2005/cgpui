#include "panels.hpp"

namespace lab::studio {
using namespace cgpui;

std::vector<TabItem> Panels::tabs() const {
  return {{.id = table, .title = "Data grid", .closable = false},
          {.id = plot, .title = "Signal", .closable = false},
          {.id = notes, .title = "Markdown", .closable = false},
          {.id = paper, .title = "PDF", .closable = false},
          {.id = islands, .title = "Map", .closable = false},
          {.id = video, .title = "Video", .closable = false},
          {.id = orbit, .title = "3D", .closable = false},
          {.id = dates, .title = "Dates", .closable = false}};
}

DockLayout layout_for(Group group) {
  constexpr Rect bounds{{80, 80}, {1200, 690}};
  if (group == Group::field) {
    // Keep the player above its minimum width even on a 1080 logical px desktop.
    return {.nodes = {{1, DockTabs{{islands, table, notes, dates}, islands}},
                      {2, DockTabs{{video, paper}, video}}, {3, DockTabs{{orbit, plot}, orbit}},
                      {4, DockSplit{DockAxis::horizontal, 0.62F, 2, 3}},
                      {5, DockSplit{DockAxis::horizontal, 0.31F, 1, 4}}},
            .windows = {{dock_main, DockWindow{5, 2, false, bounds}}}};
  }
  if (group == Group::journal) {
    return {.nodes = {{1, DockTabs{{dates, table, islands}, dates}},
                      {2, DockTabs{{notes, plot, paper, video, orbit}, notes}},
                      {3, DockSplit{DockAxis::horizontal, 0.38F, 1, 2}}},
            .windows = {{dock_main, DockWindow{3, 1, false, bounds}}}};
  }
  const bool editing = group == Group::documents || group == Group::stream;
  const auto left = group == Group::data ? table : editing ? notes : islands;
  const auto right = group == Group::data || group == Group::stream ? plot : paper;
  return {.nodes = {{1, DockTabs{{table, notes, islands, dates}, left}},
                    {2, DockTabs{{plot, paper, video, orbit}, right}},
                    {3, DockSplit{DockAxis::horizontal, editing ? 0.52F : 0.5F, 1, 2}}},
          .windows = {{dock_main, DockWindow{3, 1, false, bounds}}}};
}

DockLayout Panels::initial() const { return layout_for(Group::data); }
Size Panels::floating_size() const { return {800, 550}; }

Files environment() {
  return {pdf::environment("CGPUI_PDF_FIXTURE"), pdf::environment("CGPUI_PDFIUM"),
          pdf::environment("CGPUI_MEDIA_FILE")};
}

Panels::Panels(Files files)
    : book(files.document, files.library), movie(std::move(files.movie)),
      configured_(!files.document.empty() && files.library.is_absolute()) {}

WindowRuntimeId Panels::owner(Panel id) const {
  const auto mount = mounts_.find(id);
  return mount == mounts_.end() ? WindowRuntimeId{} : mount->second.owner;
}

bool Panels::ready(Panel id) const {
  const auto mount = mounts_.find(id);
  return mount != mounts_.end() && mount->second.ready;
}

} // namespace lab::studio
