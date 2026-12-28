#include "../byte_range_internal.hpp"

namespace cgpui::media::byte_range {
namespace {
bool strong(std::string_view tag) {
  if (tag.size() < 3 || tag.size() > 128 || tag.front() != '"' || tag.back() != '"') return false;
  for (const unsigned char c : tag.substr(1, tag.size() - 2))
    if (c < 0x21 || c > 0x7e || c == '"' || c == '\\') return false;
  return true;
}
} // namespace

Result<void> validate(const RangeGrant& grant, std::stop_token stop) {
  if (stop.stop_requested() || grant.revoked.stop_requested()) return std::unexpected(Error::cancelled);
  if (!grant.authorized || !grant.read) return std::unexpected(Error::unavailable);
  if (!strong(grant.etag)) return std::unexpected(Error::unsupported);
  return {};
}

Result<void> fetch(const RangeGrant& grant, std::uint64_t first, std::span<std::uint8_t> destination,
                   std::stop_token stop) try {
  if (stop.stop_requested() || grant.revoked.stop_requested()) return std::unexpected(Error::cancelled);
  if (!grant.authorized || !grant.read) return std::unexpected(Error::unavailable);
  if (destination.empty() || destination.size() > window_bytes ||
      first >= grant.bytes || destination.size() > grant.bytes - first) return std::unexpected(Error::limit);

  std::stop_source cancel;
  const auto interrupt = [&cancel] { cancel.request_stop(); };
  std::stop_callback change(stop, interrupt);
  std::stop_callback revoke(grant.revoked, interrupt);
  if (cancel.stop_requested()) return std::unexpected(Error::cancelled);
  const auto reply = grant.read(first, destination, grant.etag, cancel.get_token());
  if (stop.stop_requested() || grant.revoked.stop_requested()) return std::unexpected(Error::cancelled);
  if (!reply) return std::unexpected(reply.error());
  if (reply->status != 206 || !reply->identity_encoding || reply->etag != grant.etag ||
      reply->total != grant.bytes || reply->first != first || reply->last != first + destination.size() - 1 ||
      reply->written != destination.size()) return std::unexpected(Error::corrupt);
  return {};
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
} catch (...) {
  if (stop.stop_requested() || grant.revoked.stop_requested()) return std::unexpected(Error::cancelled);
  return std::unexpected(Error::io);
}

} // namespace cgpui::media::byte_range
