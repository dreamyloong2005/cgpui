#include "window.hpp"

namespace {
class Empty final : public cgpui::View {
 public:
  void paint(cgpui::PaintList&, cgpui::Size) override {}
};
} // namespace

int main() {
  Empty view;
  return lab::run(view, "CGPUI - Empty");
}
