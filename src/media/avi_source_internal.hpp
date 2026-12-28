#pragma once

#include "avi_mjpeg_internal.hpp"

namespace cgpui::media::avi {

// Private transport-neutral bridge. The indexed reader supplies descriptors
// in increasing file order. The AVI decoder still checks each real chunk
// header against its descriptor before consuming that packet's bytes.
struct Record {
  std::uint32_t id, size;
};

struct IndexedSource {
  std::uint64_t bytes = 0;
  std::stop_token revoked;
  virtual ~IndexedSource() = default;
  virtual Result<void> read(std::uint64_t at, std::span<std::uint8_t> bytes, std::stop_token stop) = 0;
  virtual Result<Record> record(std::uint64_t header, std::stop_token stop) = 0;
};

Result<std::unique_ptr<Decoder>> open_indexed(
    std::unique_ptr<IndexedSource> source, std::stop_token stop, DecodeJpeg jpeg);

} // namespace cgpui::media::avi
