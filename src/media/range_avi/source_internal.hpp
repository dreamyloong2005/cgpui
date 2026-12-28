#pragma once

#include "../avi_source_internal.hpp"
#include "../byte_range_internal.hpp"

namespace cgpui::media::range_avi {

class Source final : public avi::IndexedSource {
 public:
  explicit Source(RangeGrant grant);
  Result<void> prepare(std::stop_token stop);
  Result<void> read(std::uint64_t at, std::span<std::uint8_t> data, std::stop_token stop) override;
  Result<avi::Record> record(std::uint64_t header, std::stop_token stop) override;

 private:
  Result<void> fill(std::uint64_t at, std::uint64_t limit, std::stop_token stop);
  RangeGrant grant_;
  std::vector<std::uint8_t> prefix_, cache_;
  std::uint64_t first_ = 0, table_ = 0, entry_ = 0;
  std::uint64_t begin_ = 0, end_ = 0;
};

} // namespace cgpui::media::range_avi
