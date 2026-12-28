#include "probe_options.hpp"
#include "fixture.hpp"
#include "metal_fixture.hpp"

#include <initializer_list>
#include <string_view>

namespace {
auto parse(std::initializer_list<const char*> args) {
  return native_probe::probe_options({args.begin(), args.size()}, 2);
}
} // namespace

int main() {
  using cgpui::RendererBackend;
  using lab::meshes::has_target;
  const auto metal = parse({"metal", "a", "b", "--wrong-target", "c"});
  if (!metal || metal->backend != RendererBackend::metal || metal->software || metal->recovery ||
      !metal->wrong_target || std::string_view(metal->wrong_target) != "c") return 1;
  if (parse({"metal", "a", "b"}) || parse({"metal", "a", "b", "--wrong-target"}) ||
      parse({"metal", "a", "b", "--allow-software", "--wrong-target", "c"}) ||
      parse({"metal", "a", "b", "--recovery", "--wrong-target", "c"}) ||
      parse({"metal", "a", "b", "--wrong-target", "--recovery"})) return 2;
  for (auto backend : {"dx12", "vulkan"}) {
    const auto normal = parse({backend, "a", "b"});
    const auto software = parse({backend, "a", "b", "--allow-software", "--wrong-target", "c"});
    const auto recovery = parse({backend, "a", "b", "--recovery"});
    if (!normal || normal->software || normal->recovery || normal->wrong_target ||
        !software || !software->software || !software->wrong_target || software->recovery ||
        !recovery || !recovery->recovery || recovery->software || recovery->wrong_target ||
        parse({backend, "a", "b", "--recovery", "--wrong-target", "c"}) ||
        parse({backend, "a", "b", "--allow-software", "--recovery"})) return 3;
  }
  if (parse({}) || parse({"unknown", "a", "b"}) || parse({"vulkan", "", "b"})) return 4;
  const auto both = cgpui::MeshProgram::load(mesh_fixture::package()).value_or(nullptr);
  const auto single = cgpui::MeshProgram::load(mesh_fixture::metal_package()).value_or(nullptr);
  if (!has_target(single, RendererBackend::metal) || has_target(single, RendererBackend::dx12) ||
      has_target(single, RendererBackend::vulkan)) return 5;
  return has_target(both, RendererBackend::dx12) && has_target(both, RendererBackend::vulkan) &&
         !has_target(both, RendererBackend::metal) && !has_target(both, RendererBackend::unknown) &&
         !has_target({}, RendererBackend::vulkan) ? 0 : 6;
}
