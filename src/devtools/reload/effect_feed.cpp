#include "cgpui/devtools/effect_feed.hpp"

#include <array>
#include <bit>
#include <chrono>
#include <cstring>
#include <fstream>
#include <mutex>
#include <thread>
#include <utility>

namespace cgpui::devtools {
namespace {
using Header = std::array<char, 32>;

template <typename T = std::uint32_t>
T word(const Header& bytes, std::size_t offset) {
  T result;
  std::memcpy(&result, bytes.data() + offset, sizeof(result));
  if constexpr (std::endian::native == std::endian::big) return std::byteswap(result);
  return result;
}

struct Reader {
  std::uint64_t revision = 0;
  std::vector<std::byte> previous;
  EffectHandle program;

  std::optional<EffectUpdate> read(const std::filesystem::path& path, const LiveSchema& schema) {
    std::ifstream file(path, std::ios::binary);
    Header h;
    if (!file.read(h.data(), h.size()) || std::memcmp(h.data(), "CGL1", 4)) return {};
    const auto next = word<std::uint64_t>(h, 4);
    if (next <= revision) return {};
    revision = next;
    const auto reject = [&](std::string reason) {
      return EffectUpdate{{next, std::unexpected(LiveError{word(h, 12), word(h, 16),
                                                           std::move(reason)})}, {}};
    };
    auto config_size = word(h, 20), size = word(h, 24), error_size = word(h, 28);
    if (config_size > live_config_byte_limit || size > EffectProgram::max_package_bytes ||
        error_size > 4096 || (error_size ? config_size || size : !config_size || !size))
      return reject("Invalid effect update lengths");
    std::string text(error_size ? error_size : config_size, '\0');
    std::vector<std::byte> bytes(size);
    if (!file.read(text.data(), text.size()) ||
        (size && !file.read(reinterpret_cast<char*>(bytes.data()), size)) ||
        file.peek() != std::char_traits<char>::eof()) return reject("Invalid effect update payload");
    if (error_size) return reject(std::move(text));
    auto patch = parse_live_config(text, schema);
    if (!patch) return EffectUpdate{{next, std::move(patch)}, {}};
    if (bytes != previous) {
      auto candidate = EffectProgram::load(bytes);
      if (!candidate) return reject(candidate.error().message);
      previous = std::move(bytes);
      program = std::move(*candidate);
    }
    return EffectUpdate{{next, std::move(patch)}, program};
  }
};
} // namespace

struct EffectFeed::State {
  std::mutex mutex;
  std::optional<EffectUpdate> pending;
  std::jthread worker;

  State(std::filesystem::path path, LiveSchema schema)
      : worker([this, path = std::move(path), schema = std::move(schema)](std::stop_token stop) {
          Reader reader;
          while (!stop.stop_requested()) {
            if (auto update = reader.read(path, schema)) {
              std::lock_guard lock(mutex);
              pending = std::move(update);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
          }
        }) {}
};

EffectFeed::EffectFeed(std::filesystem::path path, LiveSchema schema)
    : state_(std::make_unique<State>(std::filesystem::absolute(path), std::move(schema))) {}
EffectFeed::~EffectFeed() = default;

std::optional<EffectUpdate> EffectFeed::take() {
  std::lock_guard lock(state_->mutex);
  return std::exchange(state_->pending, std::nullopt);
}

} // namespace cgpui::devtools
