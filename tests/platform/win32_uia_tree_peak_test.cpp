#include "win32_uia_tree_state_internal.hpp"

#include <cstdlib>
#include <iostream>
#include <iterator>
#include <new>
#include <utility>

namespace {
// Fixed storage: the recorder must never recurse into ordinary operator new.
// Track successful requests inside replacement, but releases even outside it.
struct Recorder {
  struct Block { void* ptr; std::size_t bytes, generation; };
  Block blocks[8192]{};
  std::size_t count = 0, live = 0, peak = 0, generation = 0;
  std::size_t calls = 0, fail_at = 0;
  bool active = false;

  void add(void* ptr, std::size_t bytes) {
    if (count == std::size(blocks)) std::abort();
    blocks[count++] = {ptr, bytes, generation};
    live += bytes;
    if (live > peak) peak = live;
  }

  void remove(void* ptr) {
    for (std::size_t i = count; i; --i) {
      const auto& block = blocks[i - 1];
      if (block.ptr != ptr) continue;
      live -= block.bytes;
      blocks[i - 1] = blocks[--count];
      return;
    }
  }

  std::size_t retained() const {
    std::size_t bytes = 0;
    for (std::size_t i = 0; i < count; ++i)
      if (blocks[i].generation != generation) bytes += blocks[i].bytes;
    return bytes;
  }
};
thread_local Recorder* recorder = nullptr;
} // namespace

void* operator new(std::size_t bytes) {
  auto* r = recorder;
  if (r && r->active && ++r->calls == r->fail_at) throw std::bad_alloc{};
  auto* ptr = std::malloc(bytes ? bytes : 1);
  if (!ptr) throw std::bad_alloc{};
  if (r && r->active) r->add(ptr, bytes);
  return ptr;
}
void* operator new[](std::size_t bytes) { return ::operator new(bytes); }
void operator delete(void* ptr) noexcept {
  if (recorder) recorder->remove(ptr);
  std::free(ptr);
}
void operator delete[](void* p) noexcept { ::operator delete(p); }
void operator delete(void* p, std::size_t) noexcept { ::operator delete(p); }
void operator delete[](void* p, std::size_t) noexcept { ::operator delete(p); }

namespace {
using namespace cgpui;
using Nodes = std::vector<Win32UiaProviderNode>;

// Copy arguments before counting; let moved-from STL proxies expire on return.
bool replace(const Win32UiaProviderTreeHandle& tree, Nodes nodes, std::size_t fail_at = 0) {
  auto& r = *recorder;
  ++r.generation;
  r.peak = r.live;
  r.calls = 0;
  r.fail_at = fail_at;
  r.active = true;
  try {
    replace_win32_uia_provider_tree_state(tree, nullptr, 1, std::move(nodes), {});
  } catch (const std::bad_alloc&) {
    r.active = false;
    if (!fail_at || r.calls != fail_at) throw;
    return false;
  }
  r.active = false;
  return true;
}

bool matches(const Win32UiaProviderTreeHandle& tree, const Nodes& nodes) {
  const auto fresh = create_win32_uia_provider_tree(nullptr, 1, nodes, {});
  return tree->node_indices == fresh->node_indices && tree->children == fresh->children &&
         tree->nodes.size() == nodes.size() && tree->nodes[1].text == nodes[1].text &&
         tree->nodes.back().parent_element_id == nodes.back().parent_element_id;
}

bool trial(const Nodes& before, const Nodes& after, const char* mode, bool keep_index) {
  auto& r = *recorder;
  auto tree = create_win32_uia_provider_tree(nullptr, 0, {}, {});
  if (r.count || !replace(tree, before) || !r.live || !matches(tree, before)) return false;
  const auto old = r.live;
  if (!replace(tree, before) || r.live != old || r.retained() != old) return false;
  // Skip allocations in noexcept argument moves (MSVC debug iterator proxies).
  const auto first_build = r.calls + 1;
  if (!replace(tree, after) || !matches(tree, after)) return false;
  const auto peak = r.peak, live = r.live, retained = r.retained(), calls = r.calls;
  if (first_build > calls || !live || retained >= old || peak < old + live - retained ||
      (retained != 0) != keep_index) return false;
  invalidate_win32_uia_provider_tree(tree);
  const auto cleared = r.live;
  tree.reset();
  if (cleared > live || r.live || r.count) return false;

  // Calibrate the final failure point from this STL's successful rebuild.
  tree = create_win32_uia_provider_tree(nullptr, 0, {}, {});
  if (!replace(tree, before) || r.live != old) return false;
  for (const auto fail : {first_build, calls}) {
    if (replace(tree, after, fail) || r.live != old || r.retained() != old ||
        !matches(tree, before)) return false;
  }
  if (!replace(tree, after) || !matches(tree, after) || r.live != live ||
      r.peak != peak || r.retained() != retained || r.calls != calls) return false;
  tree.reset();
  if (r.live || r.count) return false;
  std::cout << "UIA_PEAK mode=" << mode << " nodes=" << before.size() << " calls=" << calls
            << " old_live=" << old << " peak_live=" << peak << " peak_extra=" << peak - old
            << " retained=" << retained << " new_live=" << live << " cleared=" << cleared
            << " destroyed=" << r.live << '\n';
  return true;
}
} // namespace

int main() {
  Nodes nodes{{.element_id = 1, .child_count = 1000}};
  for (std::uint64_t id = 2; id <= 1001; ++id)
    nodes.push_back({.element_id = id, .parent_element_id = 1});
  auto changed = nodes;
  changed.back().parent_element_id = 2;
  changed[0].child_count = 999;
  changed[1].child_count = 1;
  changed[1].text = "changed";
  static Recorder memory;
  recorder = &memory;
  if (!trial(nodes, changed, "reparent", true)) return 1;
  const auto same_links = changed;
  std::swap(changed[2], changed[3]);
  if (!trial(same_links, changed, "reorder", false)) return 2;
  // An earlier parent change must not hide a later ID change.
  std::swap(changed[2], changed[3]);
  changed[1].child_count = 2;
  changed[0].child_count = 998;
  changed[2].parent_element_id = 2;
  std::swap(changed[3], changed[4]);
  if (!trial(nodes, changed, "mixed", false)) return 3;
  recorder = nullptr;
}
