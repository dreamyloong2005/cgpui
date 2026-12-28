#include "workspace.hpp"

#include "cgpui/app/window.hpp"

#include <algorithm>

namespace lab::dock {
using namespace cgpui;

std::unique_ptr<Scene> make_workspace(Workspace& workspace, DockWindowId id) {
  return std::make_unique<Scene>(workspace, id);
}

Scene::Scene(Workspace& workspace, DockWindowId window)
    : host(workspace.session, window, {
          .outside = [&workspace, window](PanelId panel, Point p) {
            return workspace.outside(window, panel, p);
          },
          .preview_changed = [&workspace, window](std::optional<DockPreview> target) {
            const auto previous = workspace.preview;
            workspace.preview = target;
            for (const auto& item : {previous, target}) {
              if (item && item->window != window && workspace.windows.contains(item->window))
                Window(*workspace.runtime, workspace.windows.at(item->window)).request_paint();
            }
          },
          .floating_size = workspace.content ? workspace.content->floating_size()
                                             : DockWindow{}.bounds.size}), workspace_(workspace), id_(window) {}

void Scene::synchronize(const ViewContext& cx) {
  if (generation_ == workspace_.generation) return;
  generation_ = workspace_.generation;
  host.cancel_drag(cx);
}

void Scene::sync_editors(const ViewContext& cx) {
  synced_focus_ = cx.input.keyboard_focus_element_owner;
  workspace_.content->sync(cx);
}

AnyElement Scene::render(ViewContext& cx) {
  if (!workspace_.runtime && id_ == dock_main) {
    auto app = cx.app_context();
    workspace_.attach(app, cx.window_runtime_id);
  }
  if (id_ == dock_main) workspace_.start(cx);
  synchronize(cx);
  theme_ = workbench_theme(cx.runtime.system_appearance());
  host.layout({{}, {cx.viewport_size.width, std::max(0.0F, cx.viewport_size.height - 32)}},
              cx.scale, theme_);
  WidgetTreeBuilder builder(cx);
  host.append_elements(builder, builder.root());
  auto* content = workspace_.content;
  if (content) content->append(workspace_, id_, host, builder, cx);
  builder.install(cx);
  // cx.input predates install(). A retained editor can have a different
  // focus ID now; syncing the old snapshot would cancel its preedit.
  if (content) cx.current_window().with_context([&](const ViewContext& now) { sync_editors(now); });
  return {};
}

void Scene::paint(PaintList& list, Size viewport) {
  list.fill_rect({{}, viewport}, theme_.surface);
  host.paint(list, theme_, [&](PaintList& paint, PanelId panel, Rect bounds) {
    if (workspace_.content) return workspace_.content->paint(paint, panel, bounds, theme_);
    const auto& model = workspace_.documents.at(panel);
    const auto at = [&](float x, float y, float width, float height) {
      return Rect{{bounds.origin.x + x, bounds.origin.y + y}, {width, height}};
    };
    const auto title = workspace_.session.panel(panel).title;
    paint.fill_rounded_rect(at(18, 21, 6, 16), theme_.accent, BorderRadii::all(3));
    paint.fill_text(at(34, 18, 360, 24), theme_.text, title, theme_.font, 16);
    paint.fill_text(at(18, 58, 940, 23), theme_.text, model.text(),
                    FontDescriptor{.family = "monospace"}, 14);
    paint.fill_text(at(18, 96, 600, 22), theme_.text_muted,
                    model.can_undo() ? "Edited   /   Ctrl+Z to undo" : "Type to edit",
                    theme_.font, 12);
  }, workspace_.preview);
  const auto y = viewport.height - 32;
  list.fill_rect({{0, y}, {viewport.width, 32}}, theme_.surface_alt);
  const auto help = workspace_.native_drop_available()
      ? "Drag a tab to dock   /   Ctrl+F float   /   Ctrl+M return   /   Ctrl+Shift+Home return all"
      : "Cross-window drag unavailable   /   Ctrl+F float   /   Ctrl+Shift+M move   /   Ctrl+M return";
  list.fill_text({{14, y + 7}, {viewport.width, 22}}, theme_.text_muted,
                 workspace_.status.empty() ? help : workspace_.status, theme_.font, 12);
}

EventResult Scene::handle_event(const PlatformEvent& event, const ViewContext& cx) {
  const auto& layout = workspace_.session.layout();
  if (!layout.windows.contains(id_) || !workspace_.windows.contains(id_) ||
      workspace_.windows.at(id_) != cx.window_runtime_id) return EventResult::unhandled();
  if (const auto* button = std::get_if<PointerButton>(&event);
      button && !button->pressed && host.preview()) workspace_.refresh_displays();
  synchronize(cx);
  if (workspace_.content) {
    // Focus can also move between two events before the next render.
    // Retire the old draft before routing a replacement or IME result.
    if (synced_focus_ != cx.input.keyboard_focus_element_owner &&
        (std::holds_alternative<ImeComposition>(event) ||
         std::holds_alternative<ImeDeleteSurroundingText>(event) ||
         std::holds_alternative<TextInput>(event))) sync_editors(cx);
    auto result = workspace_.content->event(workspace_, event, cx);
    if (result.consumed) return result;
  }
  const auto* key = std::get_if<KeyboardKey>(&event);
  if (key && workspace_.profile(*key)) return EventResult::consumed_event();
  if (auto result = host.handle_event(event, cx); result.consumed) return result;
  if (workspace_.content) return EventResult::unhandled();
  const auto panel = layout.tabs(layout.windows.at(id_).focus)->active;
  if (!panel) return EventResult::unhandled();
  auto& doc = workspace_.documents.at(panel);
  if (const auto* text = std::get_if<TextInput>(&event);
      text && !text->modifiers.control && !text->text.empty() &&
      static_cast<unsigned char>(text->text.front()) >= 32) {
    doc.insert_text(text->text);
  } else if (key && key->action == KeyAction::pressed && key->key_code == 8) {
    (void)doc.backspace();
  } else if (key && key->action == KeyAction::pressed && key->modifiers.control &&
             (key->key_code == 'Z' || key->key_code == 'Y')) {
    if (key->key_code == 'Z') (void)doc.undo();
    else (void)doc.redo();
  } else return EventResult::unhandled();
  cx.request_render();
  return EventResult::consumed_event();
}

} // namespace lab::dock
