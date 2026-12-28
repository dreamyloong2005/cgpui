#include "manual_log.hpp"

#include <ostream>
#include <random>
#include <stdexcept>
#include <utility>

namespace dock_test {
namespace {

// Correlate records without logging machine identity. This catches accidental
// splices between sessions; it does not authenticate the source of a log.
std::string run_id() {
  std::random_device random;
  std::string id;
  id.reserve(32);
  for (int i = 0; i < 4; ++i) {
    auto value = random();
    for (int digit = 0; digit < 8; ++digit) {
      id += "0123456789abcdef"[value & 15U];
      value >>= 4;
    }
  }
  return id;
}

} // namespace

ManualLog::ManualLog(std::ostream& out, std::string_view backend, std::string_view system,
                     bool software, bool check) : out_(out) {
  try {
    metadata_ = R"(,"run_id":")" + run_id() + '"';
  } catch (const std::runtime_error&) {
    return; // No fallback to a shared ID when the system source is unavailable.
  }
  // Backend and system are canonical names from the live window, never argv strings.
  metadata_ += R"(,"backend":")" + std::string(backend) + R"(","system":")" +
               std::string(system) + R"(","software":)" + (software ? "true" : "false") +
               R"(,"mode":")" + (check ? "check" : "observe") + R"(","physical":"unverified")";
}

bool ManualLog::write(std::int64_t elapsed_ms, std::string_view phase) {
  time_ = elapsed_ms;
  out_ << R"(dock.manual {"schema":3,"seq":)" << std::to_string(sequence_++)
       << R"(,"elapsed_ms":)" << std::to_string(time_) << metadata_
       << R"(,"phase":")" << phase << R"(","snapshot":)" << last_ << '}' << std::endl;
  return out_.good();
}

bool ManualLog::sample(std::int64_t elapsed_ms, std::string snapshot) {
  if (closed_ || !out_ || metadata_.empty() || elapsed_ms < time_ || snapshot.empty()) return false;
  if (last_ == snapshot) {
    time_ = elapsed_ms;
    return true;
  }
  last_ = std::move(snapshot);
  return write(elapsed_ms, sequence_ ? "change" : "start");
}

bool ManualLog::finish(std::int64_t elapsed_ms) {
  if (closed_ || !out_ || elapsed_ms < time_ || !sequence_) return false;
  closed_ = true;
  return write(elapsed_ms, "end");
}

} // namespace dock_test
