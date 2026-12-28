#include "reload_buffer_internal.hpp"

#include <utility>

namespace cgpui::devtools::detail {

void ReloadBuffer::observe(FileContents contents, SampleTime now) {
  std::lock_guard lock(mutex_);
  if (observed_ && *observed_ == contents) return;
  observed_ = std::move(contents);
  due_ = now + std::chrono::milliseconds(100);
  // Invalidate even before the replacement job's debounce period has elapsed.
  parsing_.reset();
  ready_.reset();
}

std::optional<ReloadJob> ReloadBuffer::start(SampleTime now) {
  std::lock_guard lock(mutex_);
  if (!due_ || now < *due_) return {};
  due_.reset();
  parsing_ = ++next_;
  return ReloadJob{*parsing_, *observed_};
}

void ReloadBuffer::finish(LiveUpdate update) {
  std::lock_guard lock(mutex_);
  if (parsing_ != update.revision) return;
  parsing_.reset();
  ready_ = std::move(update);
}

std::optional<LiveUpdate> ReloadBuffer::take() {
  std::lock_guard lock(mutex_);
  return std::exchange(ready_, std::nullopt);
}

LiveUpdate prepare(const ReloadJob& job, const LiveSchema& schema) {
  if (const auto* text = std::get_if<std::string>(&job.contents))
    return {job.revision, parse_live_config(*text, schema)};
  const auto condition = std::get<FileCondition>(job.contents);
  if (condition == FileCondition::removed) return {job.revision, LivePatch{}};
  const char* message = condition == FileCondition::too_large ? "live config exceeds byte limit" :
      condition == FileCondition::not_regular ? "expected a regular file" : "cannot read live config";
  return {job.revision, std::unexpected(LiveError{0, 0, message})};
}

} // namespace cgpui::devtools::detail
