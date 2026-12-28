#include "riff_internal.hpp"

#include <limits>
#include <utility>

namespace cgpui::media::avi {
namespace {
// Real headers and index descriptors advance through the same RIFF bounds.
Result<Chunk> consume(Range& parent, Record record) {
  const auto begin = parent.begin + 8;
  const auto end = begin + record.size;
  const auto next = end + (record.size & 1u);
  if (next > parent.end) return std::unexpected(Error::corrupt);
  parent.begin = next;
  return Chunk{record.id, 0, {begin, end}, record.size};
}
} // namespace

bool File::indexed() const { return source_ != nullptr; }

bool File::cancelled(std::stop_token stop) const {
  return stop.stop_requested() || (source_ && source_->revoked.stop_requested());
}

Result<Range> File::open(std::unique_ptr<IndexedSource> source, std::stop_token stop) {
  if (!source) return std::unexpected(Error::unavailable);
  source_ = std::move(source);
  if (cancelled(stop)) return std::unexpected(Error::cancelled);
  return root(source_->bytes, stop);
}

Result<Range> File::root(Offset end, std::stop_token stop) {
  if (end < 12) return std::unexpected(Error::corrupt);
  if (end > Offset{8} + std::numeric_limits<std::uint32_t>::max())
    return std::unexpected(Error::limit);
  std::array<Byte, 12> header;
  if (auto ok = read(0, header, stop); !ok) return std::unexpected(ok.error());
  if (u32(header.data()) != tag("RIFF") || u32(header.data() + 8) != tag("AVI "))
    return std::unexpected(Error::unsupported);
  // Only a single RIFF form. Never silently truncate multi-segment AVIX files.
  if (Offset{8} + u32(header.data() + 4) != end)
    return std::unexpected(Error::corrupt);
  return Range{12, end};
}

Result<void> File::read(Offset at, std::span<Byte> bytes, std::stop_token stop) {
  if (cancelled(stop)) return std::unexpected(Error::cancelled);
  if (source_ && (at > source_->bytes || bytes.size() > source_->bytes - at))
    return std::unexpected(Error::corrupt);
  auto result = source_ ? source_->read(at, bytes, stop) : local_->read(at, bytes);
  if (cancelled(stop)) return std::unexpected(Error::cancelled);
  return result;
}

Result<Record> File::header_at(Offset at, std::stop_token stop) {
  std::array<Byte, 8> header;
  if (auto ok = read(at, header, stop); !ok) return std::unexpected(ok.error());
  return Record{u32(header.data()), u32(header.data() + 4)};
}

Result<Chunk> File::next(Range& parent, std::stop_token stop) {
  if (++chunks_ > 1'048'576) return std::unexpected(Error::limit);
  if (parent.end - parent.begin < 8) return std::unexpected(Error::corrupt);
  const auto record = header_at(parent.begin, stop);
  if (!record) return std::unexpected(record.error());
  auto chunk = consume(parent, *record);
  if (chunk && chunk->id == tag("LIST")) {
    if (chunk->size < 4) return std::unexpected(Error::corrupt);
    std::array<Byte, 4> type;
    if (auto ok = read(chunk->data.begin, type, stop); !ok) return std::unexpected(ok.error());
    chunk->type = u32(type.data());
    chunk->data.begin += 4;
    chunk->size -= 4;
  }
  return chunk;
}

Result<Chunk> File::packet(Range& parent, bool mjpeg, std::stop_token stop) {
  if (!source_) return next(parent, stop);
  if (cancelled(stop)) return std::unexpected(Error::cancelled);
  if (++chunks_ > 1'048'576) return std::unexpected(Error::limit);
  if (parent.end - parent.begin < 8) return std::unexpected(Error::corrupt);
  const auto record = source_->record(parent.begin, stop);
  if (cancelled(stop)) return std::unexpected(Error::cancelled);
  if (!record) return std::unexpected(record.error());
  if (!record->size || (record->id != (mjpeg ? tag("00dc") : tag("00db")) && record->id != tag("01wb")))
    return std::unexpected(Error::corrupt);
  return consume(parent, *record);
}

Result<void> File::verify(Offset header, Tag id, std::uint32_t size, std::stop_token stop) {
  if (!source_) return {};
  const auto actual = header_at(header, stop);
  if (!actual) return std::unexpected(actual.error());
  if (actual->id != id || actual->size != size) return std::unexpected(Error::corrupt);
  return {};
}

} // namespace cgpui::media::avi
