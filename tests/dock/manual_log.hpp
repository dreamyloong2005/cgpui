#pragma once

#include <cstdint>
#include <iosfwd>
#include <string>
#include <string_view>

namespace dock_test {

// The terminal record repeats the last live sample. Never query a runtime
// or native window after Application::run returns.
class ManualLog {
 public:
  ManualLog(std::ostream& out, std::string_view backend, std::string_view system,
            bool software, bool check);
  ManualLog(const ManualLog&) = delete;
  ManualLog& operator=(const ManualLog&) = delete;
  [[nodiscard]] bool sample(std::int64_t elapsed_ms, std::string snapshot);
  [[nodiscard]] bool finish(std::int64_t elapsed_ms);

 private:
  bool write(std::int64_t elapsed_ms, std::string_view phase);
  std::ostream& out_;
  std::string metadata_;
  std::string last_;
  std::int64_t time_ = 0;
  std::uint64_t sequence_ = 0;
  bool closed_ = false;
};

} // namespace dock_test
