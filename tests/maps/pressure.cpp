#include "pressure.hpp"

#include <charconv>
#include <string_view>

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  const std::string_view count = argv[1];
  unsigned batches = 0;
  const auto end = count.data() + count.size();
  const auto result = std::from_chars(count.data(), end, batches);
  if (result.ec != std::errc{} || result.ptr != end || batches < 1 || batches > 4096) return 2;
  return lab::maps::pressure(batches) ? 0 : 1;
}
