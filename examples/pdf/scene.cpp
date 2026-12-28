#include "scene.hpp"

#include "cgpui/pdf/pdfium.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <cstdlib>
#include <string>
#include <utility>

namespace lab::pdf {
using namespace cgpui;
namespace fs = std::filesystem;
namespace {
constexpr float cache_bytes = 48 * 1024 * 1024;
bool sidebar(Size size) { return size.width >= 860 && size.height >= 500; }

std::string mib(std::size_t bytes) {
  const auto tenths = (bytes * 10 + 524288) / 1048576;
  return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " MiB";
}
} // namespace

fs::path environment(const fs::path& name) {
#ifdef _WIN32
  const auto* value = _wgetenv(name.c_str());
#else
  const auto* value = std::getenv(name.c_str());
#endif
  return value ? fs::path(value) : fs::path{};
}

Scene::Scene(fs::path input, fs::path library)
    : Scene(std::move(input), [source = std::move(library)] {
        return cgpui::pdf::make_pdfium_provider(source);
      }) {}

Scene::Scene(fs::path input, cgpui::pdf::ProviderFactory factory)
    : reader({0x50444601}, std::move(factory)) {
  reader.open(std::move(input));
}

AnyElement Scene::render(ViewContext& cx) {
  theme_ = workbench_theme(cx.runtime.system_appearance());
  const auto [w, h] = cx.viewport_size;
  const float margin = sidebar(cx.viewport_size) ? 258 : 20;
  plan_thumbnails(cx.viewport_size);
  ready = reader.layout({{20, 78}, {w - margin - 20, h - 130}}, cx);
  WidgetTreeBuilder builder(cx);
  install_controls(builder, cx);
  return {};
}

void Scene::paint(PaintList& list, Size size) {
  const auto [w, h] = size;
  const auto& t = theme_;
  list.fill_rect({{}, size}, t.surface_alt);
  if (!ready) {
    list.fill_text({{20, 20}, {300, 24}}, t.text, "Enlarge the reader window", t.font, 15);
    return;
  }
  reader.paint(list, t);
  const auto s = reader.status();
  const auto& images = s.images;
  const auto page = std::to_string(s.page + 1), total = std::to_string(s.pages);
  const auto state = !s.error.empty() ? "Unavailable" :
      s.opening ? "Opening" : s.ready ? "Ready" : "Rendering";
  if (searching_) paint_search(list);
  else {
    list.fill_rounded_rect({{21, 19}, {45, 36}}, t.accent, BorderRadii::all(7));
    list.fill_text({{30, 27}, {36, 22}}, t.accent_text, "PDF", t.font, 14);
    if (w >= 400)
      list.fill_text({{80, 22}, {130, 28}}, t.text, s.continuous ? "Continuous" : "Reader", t.font, 21);
    const auto position = s.pages ? "Page   " + page + "  /  " + total : std::string(state);
    if (w >= 250) list.fill_text({{w - 174, 26}, {160, 25}}, t.text, position, t.font, 15);
    if (w >= 550) {
      const auto transform = std::to_string(s.zoom) + "%     /     " + std::to_string(s.rotation) + "°";
      list.fill_text({{w - 330, 27}, {141, 23}}, t.text_muted, transform, t.font, 14);
      list.fill_rect({{w - 197, 25}, {1, 24}}, t.divider);
    }
  }
  list.fill_rect({{20, 65}, {w - 40, 3}}, t.divider);
  if (s.pages)
    list.fill_rect({{20, 65}, {(w - 40) * (s.page + 1) / s.pages, 3}}, t.accent);

  if (outlining_) paint_outline(list);
  else if (thumbnails_) paint_thumbnails(list);
  else if (sidebar(size)) {
    const auto x = w - 239;
    list.fill_stroked_rounded_rect({{x, 78}, {219, h - 130}}, t.surface, BorderRadii::all(12), t.border, 1);
    const auto label = [&](float y, std::string_view text, Color color, float font_size) {
      list.fill_text({{x + 18, y}, {185, 26}}, color, text, t.font, font_size);
    };
    label(98, "Page cache", t.text, 17);
    label(137, mib(images.resident), t.accent, 20);
    list.fill_rect({{x + 18, 173}, {182, 4}}, t.divider);
    if (images.resident)
      list.fill_rect({{x + 18, 173}, {182 * (images.resident / cache_bytes), 4}}, t.accent);
    label(189, std::to_string(images.entries) + " / 8 slots     ·     48 MiB limit", t.text_muted, 13);
    label(222, "Cache hits       " + std::to_string(images.hits), t.text, 14);
    label(248, "Uploads          " + std::to_string(images.uploads), t.text, 14);
    list.fill_rect({{x + 18, 289}, {182, 1}}, t.divider);
    label(309, "Navigation", t.text, 17);
    label(348, "Home / End     First / last", t.text_muted, 13);
    label(374, "PgUp / PgDn    Turn page", t.text_muted, 13);
    label(400, s.continuous ? "Wheel / drag    Scroll" : "Drag                Pan", t.text_muted, 13);
  }
  std::string hint = w >= 820
      ? "F3   Find    P   Pages    B   Outline    L   Link    T   Select    C   View    ← / →   Page    + / −   Zoom    R   Rotate"
      : w >= 440 ? "F3   Find    P   Pages    B   Outline    L   Link    T   Select    C   View"
      : w >= search_min_width ? "F3   Find     P   Pages     C   View" : "← / →   Page";
  if (s.selection.enabled) {
    using enum cgpui::pdf::SelectionPhase;
    switch (s.selection.phase) {
      case ready: hint = w >= 650 ? "Shift+← / →   Extend    Shift+PgUp / PgDn   Pages    Ctrl / Cmd+C   Copy    Esc   Clear"
                                   : "Ctrl / Cmd+C   Copy    Esc   Clear    T   Pan"; break;
      case loading: hint = "Selecting…    Esc   Cancel"; break;
      case no_text: hint = "No selectable text    T   Pan"; break;
      case error: hint = s.selection.error + "    T   Pan"; break;
      default: hint = w >= 550 ? "← / →   Move    Shift   Extend    Ctrl / Cmd+A   Page    Drag   Select    T   Pan"
                               : "← / →   Select    Shift   Extend    T   Pan"; break;
    }
  }
  if (outlining_) hint = w >= 510 ? "↑ / ↓   Select     ← / →   Fold / expand     Enter   Go     Esc   Close"
                                  : "Enter   Go     Esc   Close";
  if (thumbnails_) hint = w >= 510 ? "Wheel   Browse     ↑ / ↓   Go     Home / End   First / last     Esc   Close"
                                   : "Wheel   Browse     Esc   Close";
  if (searching_) hint = w >= 510
      ? "Enter / F3   Next      Shift + Enter / F3   Previous      Esc   Close"
      : "F3   Next     Shift+F3   Previous     Esc   Close";
  list.fill_text({{22, h - 36}, {w - 45, 22}}, t.text_muted,
                 s.error.empty() ? hint : "F5   Retry      " + s.error, t.font, 13);
  if (s.error.empty() && w >= 710)
    list.fill_text({{w - 124, h - 36}, {106, 20}}, t.accent, state, t.font, 13);
  prompt_.paint(list, t);
}

EventResult Scene::handle_event(const PlatformEvent& event, const ViewContext& cx) {
  const bool link = prompt_.active() || (ready && !blurred_ && !searching_ && !outlining_ && !thumbnails_);
  if (drain_draft(event) || (link && prompt_.input(reader, event, cx)) ||
      search_input(event, cx) || thumbnail_input(event, cx) || outline_input(event, cx)) {
    cx.request_render();
    return EventResult::consumed_event();
  }
  return reader.handle_event(event, cx);
}
} // namespace lab::pdf
