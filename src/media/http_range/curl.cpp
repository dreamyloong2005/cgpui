#include "http_internal.hpp"

#include <curl/curl.h>

#include <array>
#include <cstring>
#include <memory>

namespace cgpui::media::http_range {
namespace {

// One balanced reference for the lifetime of the provider. With NOSIGNAL,
// a synchronous resolver could outlive the transfer's timeout.
struct Library {
  const CURLcode status = curl_global_init(CURL_GLOBAL_DEFAULT);

  bool available() const {
    if (status != CURLE_OK) return false;
    const auto* version = curl_version_info(CURLVERSION_NOW);
    constexpr int required = CURL_VERSION_THREADSAFE | CURL_VERSION_ASYNCHDNS;
    return version && version->version_num >= 0x075500 && (version->features & required) == required;
  }

  ~Library() {
    if (status == CURLE_OK) curl_global_cleanup();
  }
};

struct Transfer {
  std::stop_token stop;
  std::span<std::uint8_t> destination;
  std::array<char, max_headers> headers{};
  std::size_t used = 0, written = 0;
  bool complete = false;
};

int progress(void* context, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
  return static_cast<Transfer*>(context)->stop.stop_requested() ? 1 : 0;
}

// Require exactly one status block. No interim responses, trailers, or
// redirects; preserve the original CRLFs for the common response parser.
std::size_t header(char* ptr, std::size_t size, std::size_t n, void* context) {
  auto& t = *static_cast<Transfer*>(context);
  if (size != 1 || t.stop.stop_requested() || t.complete || n > max_headers - t.used) return 0;
  const std::string_view line(ptr, n);
  if (!line.ends_with("\r\n") || (!t.used && !line.starts_with("HTTP/1.1 206 "))) return 0;
  std::memcpy(t.headers.data() + t.used, ptr, n);
  t.used += n;
  t.complete = line == "\r\n";
  return n;
}

std::size_t body(char* ptr, std::size_t size, std::size_t n, void* context) {
  auto& t = *static_cast<Transfer*>(context);
  if (size != 1 || t.stop.stop_requested() || !t.complete || n > t.destination.size() - t.written) return 0;
  if (n) std::memcpy(t.destination.data() + t.written, ptr, n);
  t.written += n;
  return n;
}

} // namespace

Result<RangeReply> get(const Endpoint& server, std::uint64_t first, std::span<std::uint8_t> destination,
                       std::string_view etag, std::stop_token stop) {
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  static const Library library;
  if (!library.available()) return std::unexpected(Error::unavailable);
  const char* scheme = server.secure ? "https" : "http";
  const auto url = std::string(scheme) + "://" + server.host + ":" + std::to_string(server.port) + server.path;
  const auto range = std::to_string(first) + "-" + std::to_string(first + destination.size() - 1);
  auto validator = std::string("If-Match: ").append(etag);
  char wave[] = "Accept: audio/wav", avi[] = "Accept: video/x-msvideo";
  char encoding[] = "Accept-Encoding: identity";
  curl_slist match{validator.data(), nullptr};
  curl_slist identity{encoding, &match};
  curl_slist headers{server.content == Content::avi ? avi : wave, &identity};
  Transfer transfer{stop, destination};
  void* context = &transfer;

  // A fresh handle has no cookie engine, saved credentials or shared
  // connections. Destroy it before the borrowed headers and callback state.
  std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> request(curl_easy_init(), curl_easy_cleanup);
  const auto set = [&](CURLoption option, auto value) {
    return curl_easy_setopt(request.get(), option, value) == CURLE_OK;
  };
  if (!request ||
      !set(CURLOPT_URL, url.c_str()) ||
      !set(CURLOPT_PROTOCOLS_STR, scheme) ||
      !set(CURLOPT_HTTP_VERSION, static_cast<long>(CURL_HTTP_VERSION_1_1)) ||
      !set(CURLOPT_HTTPGET, 1L) ||
      !set(CURLOPT_USERAGENT, "CGPUI-Media/1") ||
      !set(CURLOPT_RANGE, range.c_str()) ||
      !set(CURLOPT_HTTPHEADER, &headers) ||
      !set(CURLOPT_HTTP_CONTENT_DECODING, 0L) ||
      !set(CURLOPT_HTTP_TRANSFER_DECODING, 0L) ||
      !set(CURLOPT_PROXY, "") ||
      !set(CURLOPT_FOLLOWLOCATION, 0L) ||
      !set(CURLOPT_DISALLOW_USERNAME_IN_URL, 1L) ||
      !set(CURLOPT_NETRC, static_cast<long>(CURL_NETRC_IGNORED)) ||
      !set(CURLOPT_HTTPAUTH, static_cast<long>(CURLAUTH_NONE)) ||
      !set(CURLOPT_SSL_VERIFYPEER, 1L) ||
      !set(CURLOPT_SSL_VERIFYHOST, 2L) ||
      !set(CURLOPT_NOSIGNAL, 1L) ||
      !set(CURLOPT_TIMEOUT_MS, static_cast<long>(timeout_ms)) ||
      !set(CURLOPT_MAXFILESIZE_LARGE, static_cast<curl_off_t>(destination.size())) ||
      !set(CURLOPT_HEADERFUNCTION, header) || !set(CURLOPT_HEADERDATA, context) ||
      !set(CURLOPT_WRITEFUNCTION, body) || !set(CURLOPT_WRITEDATA, context) ||
      !set(CURLOPT_XFERINFOFUNCTION, progress) || !set(CURLOPT_XFERINFODATA, context) ||
      !set(CURLOPT_NOPROGRESS, 0L))
    return std::unexpected(Error::unavailable);

  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  const auto result = curl_easy_perform(request.get());
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  if (result == CURLE_WRITE_ERROR || result == CURLE_FILESIZE_EXCEEDED ||
      result == CURLE_PARTIAL_FILE || result == CURLE_RANGE_ERROR)
    return std::unexpected(Error::corrupt);
  long status = 0;
  if (result != CURLE_OK || curl_easy_getinfo(request.get(), CURLINFO_RESPONSE_CODE, &status) != CURLE_OK)
    return std::unexpected(Error::io);
  if (status != 206 || !transfer.complete || transfer.written != destination.size())
    return std::unexpected(Error::corrupt);
  return parse(std::string_view(transfer.headers.data(), transfer.used), transfer.written, server.content);
}

} // namespace cgpui::media::http_range
