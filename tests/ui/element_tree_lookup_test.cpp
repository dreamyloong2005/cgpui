#include "cgpui/ui/element_tree.hpp"

#include <limits>
#include <utility>

namespace {
using namespace cgpui;
class NestedMount final : public Element {
 public:
  explicit NestedMount(ElementTree& tree) : tree_(tree) {}
  void on_mount(const ElementLifecycleContext& cx) override {
    sibling = tree_.append_child(*cx.parent_element_id, std::make_unique<Element>());
  }
  ElementId sibling;

 private:
  ElementTree& tree_;
};

AnyElement keyed(const char* name) {
  auto element = std::make_unique<Element>();
  element->set_key(ElementKey{name});
  return element;
}
} // namespace

int main() {
  ElementTree tree;
  const auto& read = std::as_const(tree);
  const ElementId huge{std::numeric_limits<std::uint64_t>::max()};
  if (tree.get({}) || read.get(huge)) return 1;
  auto old = tree.set_root(std::make_unique<Element>());
  auto root = tree.set_root(std::make_unique<Element>());
  if (read.get(old) || tree.get(huge) || !read.get(root) || read.get(root)->id() != root) return 2;

  const auto a = tree.append_child(root, keyed("A"));
  const auto b = tree.append_child(root, keyed("B"));
  const auto c = tree.append_child(root, keyed("C"));
  if (tree.get(b)->id() != b || read.get(c)->id() != c) return 3;
  std::vector<AnyElement> retained;
  retained.push_back(keyed("C"));
  retained.push_back(keyed("B"));
  auto next = tree.reconcile_children(root, std::move(retained));
  if (next != std::vector{c, b} || tree.get(a) || read.get(a) ||
      tree.get(b)->id() != b || read.get(c)->id() != c) return 4;

  root = tree.set_root(std::make_unique<Element>());
  auto item = std::make_unique<NestedMount>(tree);
  auto* mounted = item.get();
  const auto outer = tree.append_child(root, std::move(item));
  // The sibling mounts first despite being allocated second.
  return tree.get(outer) == mounted && read.get(mounted->sibling) &&
      read.get(mounted->sibling)->id() == mounted->sibling && !tree.get(c) ? 0 : 5;
}
