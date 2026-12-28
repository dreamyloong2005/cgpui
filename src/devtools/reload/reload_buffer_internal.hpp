#pragma once

#include "cgpui/devtools/live_file.hpp"

#include <chrono>
#include <mutex>
#include <variant>

namespace cgpui::devtools::detail {

enum class FileCondition { removed, unreadable, too_large, not_regular };
using FileContents = std::variant<FileCondition, std::string>;
using SampleTime = std::chrono::steady_clock::time_point;

struct ReloadJob {
  std::uint64_t revision;
  FileContents contents;
};

// At most one observed input and one unconsumed completion. No runtime calls
// under the mutex; the lock is released before parsing or applying a patch.
class ReloadBuffer {
 public:
  void observe(FileContents contents, SampleTime now);
  [[nodiscard]] std::optional<ReloadJob> start(SampleTime now);
  void finish(LiveUpdate update);
  [[nodiscard]] std::optional<LiveUpdate> take();

 private:
  std::mutex mutex_;
  std::optional<FileContents> observed_;
  std::optional<SampleTime> due_;
  std::uint64_t next_ = 0;
  std::optional<std::uint64_t> parsing_;
  std::optional<LiveUpdate> ready_;
};

[[nodiscard]] FileContents read_live_file(const std::filesystem::path& path);
[[nodiscard]] LiveUpdate prepare(const ReloadJob& job, const LiveSchema& schema);

} // namespace cgpui::devtools::detail
