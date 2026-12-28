#include "preview_layout_checks.hpp"

#include "preview_window_layout.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <locale>

// Keep placement and the two boundary samples outside the measured host
// interval. Leave the original round trip (and its strict threshold) intact.
namespace layout_checks {
namespace detail {
struct Checks {
  std::uint64_t before{}, after{};
  unsigned occluder_checks{};
};
std::array<Checks, 4096> rows{};
std::size_t used{};
bool placed{};

bool sample(std::uint64_t& ns) {
  using namespace std::chrono;
  const auto start = steady_clock::now();
  const bool ok = preview_layout::matches(rows[used].occluder_checks);
  ns = duration_cast<nanoseconds>(steady_clock::now() - start).count();
  return ok && ns > 0;
}

bool reject(const char* stage) {
  // No window handles, desktop contents or other applications' identities.
  std::ofstream out("layout.failed", std::ios::binary | std::ios::noreplace);
  out << stage << ' ' << (placed ? used + 2 : 1) << ' ' << preview_layout::failure;
  return false;
}
} // namespace detail

bool before() {
  using namespace detail;
  if (!placed || used == rows.size() || rows[used].before || !sample(rows[used].before))
    return reject("before");
  return true;
}

bool after(const cgpui::WindowRuntime& runtime, cgpui::WindowRuntimeId b, bool covered, bool upper,
           preview_layout::Occluder* mask) {
  using namespace detail;
  if (!placed) {
    if (!preview_layout::place(runtime, b, covered, upper, mask)) return reject("place");
    placed = true;
    return true;
  }
  if (used == rows.size() || !rows[used].before || !sample(rows[used].after)) return reject("after");
  ++used;
  return true;
}

bool save() {
  using namespace detail;
  if (!placed || !used) return false;
  std::ofstream out("layout.trace", std::ios::binary | std::ios::noreplace);
  out.imbue(std::locale::classic());
  for (std::size_t i = 0; i < used; ++i)
    out << i + 2 << ' ' << rows[i].before << ' ' << rows[i].after << ' ' << rows[i].occluder_checks << '\n';
  out.close();
  return out.good();
}
} // namespace layout_checks
