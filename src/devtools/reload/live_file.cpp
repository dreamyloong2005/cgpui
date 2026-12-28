#include "reload_buffer_internal.hpp"

#include <array>
#include <fstream>
#include <thread>
#include <utility>

namespace cgpui::devtools {
namespace detail {

FileContents read_live_file(const std::filesystem::path& path) {
  std::error_code error;
  const auto status = std::filesystem::symlink_status(path, error);
  if (status.type() == std::filesystem::file_type::not_found) return FileCondition::removed;
  if (error) return FileCondition::unreadable;
  if (!std::filesystem::is_regular_file(status)) return FileCondition::not_regular;

  // Reopen the named file each time, including after an editor replaces its inode.
  // Never rely on timestamp resolution or file size to decide whether bytes changed.
  std::ifstream input(path, std::ios::binary);
  if (!input) return FileCondition::unreadable;
  std::array<char, live_config_byte_limit + 1> bytes;
  input.read(bytes.data(), bytes.size());
  if (input.bad() || (input.fail() && !input.eof())) return FileCondition::unreadable;
  const auto size = static_cast<std::size_t>(input.gcount());
  if (size > live_config_byte_limit) return FileCondition::too_large;
  return std::string(bytes.data(), size);
}

} // namespace detail

struct LiveFile::State {
  detail::ReloadBuffer buffer;
  // Last member: stop and join before destroying the mailbox.
  std::jthread worker;

  State(std::filesystem::path path, LiveSchema schema)
      : worker([this, file = std::move(path), rules = std::move(schema)](std::stop_token stop) {
          using Clock = std::chrono::steady_clock;
          while (!stop.stop_requested()) {
            auto contents = detail::read_live_file(file);
            const auto now = Clock::now();
            buffer.observe(std::move(contents), now);
            if (auto job = buffer.start(now)) {
              auto update = detail::prepare(*job, rules);
              buffer.observe(detail::read_live_file(file), Clock::now());
              buffer.finish(std::move(update));
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
          }
        }) {}
};

LiveFile::LiveFile(std::filesystem::path path, LiveSchema schema)
    : state_(std::make_unique<State>(std::filesystem::absolute(path), std::move(schema))) {}

LiveFile::~LiveFile() = default;

std::optional<LiveUpdate> LiveFile::take() { return state_->buffer.take(); }

} // namespace cgpui::devtools
