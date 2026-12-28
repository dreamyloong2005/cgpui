#include "probe_options.hpp"
#include "fixture.hpp"
#include "metal_fixture.hpp"

#include <initializer_list>
#include <string_view>

namespace {
auto parse(std::initializer_list<const char*> args) {
  return native_probe::probe_options({args.begin(), args.size()}, 3);
}
} // namespace

int main() {
  using namespace lab::compute;
  const auto metal = parse({"metal", "count", "weighted", "bars", "--wrong-target", "other"});
  if (!metal || metal->software || metal->recovery || metal->programs.size() != 3 ||
      std::string_view(metal->programs[2]) != "bars" || !metal->wrong_target ||
      std::string_view(metal->wrong_target) != "other") return 1;
  if (parse({"metal", "a", "b", "c"}) || parse({"metal", "a", "b", "--wrong-target", "d"}) ||
      parse({"metal", "a", "b", "c", "--allow-software", "--wrong-target", "d"}) ||
      parse({"metal", "a", "b", "c", "--recovery", "--wrong-target", "d"})) return 2;
  const auto msl = [](unsigned threads) {
    return cgpui::ComputeProgram::load(compute_fixture::metal_package(threads)).value();
  };
  const Programs apple{msl(64), msl(32), msl(128)};
  const Programs both{compute_fixture::program(64), compute_fixture::program(32), compute_fixture::program(128)};
  if (!valid_programs(*metal, apple, both[0]) || valid_programs(*metal, apple, apple[0]) ||
      valid_programs(*metal, apple, {}) || valid_programs(*metal, both, both[0]) ||
      valid_programs(*metal, {apple[1], apple[0], apple[2]}, both[0]) ||
      valid_programs(*metal, {apple[0], apple[1], nullptr}, both[0])) return 3;
  for (auto backend : {"dx12", "vulkan"}) {
    const auto normal = parse({backend, "a", "b", "c"});
    const auto software = parse({backend, "a", "b", "c", "--allow-software", "--wrong-target", "d"});
    const auto recovery = parse({backend, "a", "b", "c", "--recovery"});
    if (!normal || normal->software || normal->recovery || !valid_programs(*normal, both, {}) ||
        !software || !software->software || !valid_programs(*software, both, apple[0]) ||
        valid_programs(*software, both, both[0]) || valid_programs(*software, apple, apple[0]) ||
        !recovery || !recovery->recovery || !valid_programs(*recovery, both, {}) ||
        parse({backend, "a", "b", "c", "--recovery", "--wrong-target", "d"})) return 4;
  }
  return 0;
}
