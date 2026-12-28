#include "scene.hpp"
#include "cgpui/ui/runtime_context.hpp"

namespace lab::static_theme {
namespace {
constexpr cgpui::Size extent{400, 240};

bool matches(cgpui::Size size) {
  return size.width == extent.width && size.height == extent.height;
}
} // namespace

Scene::Scene(Scenario scenario, Reservation reservation)
    : light_theme_(cgpui::workbench_theme({.mode = cgpui::SystemAppearanceMode::light})),
      dark_theme_(cgpui::workbench_theme({.mode = cgpui::SystemAppearanceMode::dark})),
      scenario_(scenario), reservation_(reservation) {
  nodes_[0] = {.id = {1}, .children = {0, leaves}, .bounds = {{}, extent}};
  for (unsigned i = 0; i < leaves; ++i) {
    children_[i] = {i + 2};
    nodes_[i + 1] = {
        .id = children_[i], .parent_id = nodes_[0].id, .kind = cgpui::StaticElementKind::custom,
        .bounds = {{10.0F * (i % columns), 20.0F + 8.0F * (i / columns)}, {10, 8}},
        .intrinsic_size = {10, 8}};
  }
}

void Scene::advance() {
  if (!valid_frame(index_)) valid_ = false;
  ++index_;
  attempts_ = 0;
}

unsigned Scene::attempts() const { return attempts_; }

bool Scene::dark() const { return scenario_ == Scenario::alternate && index_ % 2 != 0; }

bool Scene::valid_frame(unsigned index) const {
  return valid_ && index_ == index && attempts_ && paints_ == index + 1;
}

cgpui::StaticElementTreeView Scene::tree() const { return {nodes_, children_, nodes_[0].id}; }

bool Scene::supports_static_render() const { return true; }

cgpui::StaticElementTreeView Scene::render_static(cgpui::ViewContext& context) {
  // The runtime installs the tree before begin_frame. Admission may
  // return frame_not_ready and retry without ever entering paint.
  ++attempts_;
  if (!matches(context.viewport_size) || paints_ != index_ || !attempts_) valid_ = false;
  return tree();
}

cgpui::AnyElement Scene::render(cgpui::ViewContext&) {
  valid_ = false; // Even a successful dynamic fallback invalidates the series.
  return {};
}

void Scene::paint(cgpui::PaintList& list, cgpui::Size viewport) {
  const auto& theme = dark() ? dark_theme_ : light_theme_;
  if (!matches(viewport) || !attempts_ || paints_ != index_ || theme.dark != dark() ||
      !check_reservation(reservation_, index_, list, nodes_.size()))
    valid_ = false;
  ++paints_;
  const auto start = list.commands().size();
  list.fill_rect(nodes_[0].bounds, theme.surface);
  for (unsigned i = 0; i < leaves; ++i) {
    const auto odd = (i % columns + i / columns) % 2 != 0;
    list.fill_rect(nodes_[i + 1].bounds, odd ? theme.border : theme.surface_alt);
  }
  if (list.commands().size() - start != nodes_.size()) valid_ = false;
}

} // namespace lab::static_theme
