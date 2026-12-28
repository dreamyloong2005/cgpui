#include "http_internal.hpp"

#include <curl/curl.h>

#include <algorithm>
#include <memory>
#include <utility>

namespace cgpui::maps::http {
namespace {

// A single balanced reference, not init/cleanup around each worker request.
// Require thread-safe global init and DNS that can time out with NOSIGNAL.
struct Library {
  const CURLcode status = curl_global_init(CURL_GLOBAL_DEFAULT);

  bool available() const {
    if (status != CURLE_OK) return false;
    const auto* info = curl_version_info(CURLVERSION_NOW);
    constexpr int required = CURL_VERSION_THREADSAFE | CURL_VERSION_ASYNCHDNS;
    return info && info->version_num >= 0x075500 && (info->features & required) == required;
  }

  ~Library() {
    if (status == CURLE_OK) curl_global_cleanup();
  }
};

struct Transfer {
  std::stop_token stop;
  Response response;
  std::size_t header_bytes = 0;
  bool complete = false;
};

int progress(void* data, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
  return static_cast<Transfer*>(data)->stop.stop_requested() ? 1 : 0;
}

// libcurl passes one complete line (size == 1), including the CRLF.
// Charge informational blocks to the same budget; never mix in trailers.
std::size_t header(char* ptr, std::size_t size, std::size_t n, void* data) {
  auto& t = *static_cast<Transfer*>(data);
  if (size != 1 || t.complete || t.stop.stop_requested() || n > max_headers - t.header_bytes)
    return 0;
  t.header_bytes += n;
  auto& text = t.response.headers;
  try {
    text.append(ptr, n);
  } catch (...) {
    return 0;
  }
  if (std::string_view(ptr, n) == "\r\n") {
    if (text.starts_with("HTTP/1.1 1")) text.clear();
    else t.complete = true;
  }
  return n;
}

std::size_t body(char* ptr, std::size_t size, std::size_t n, void* data) {
  auto& t = *static_cast<Transfer*>(data);
  auto& bytes = t.response.bytes;
  constexpr auto limit = detail::max_tile_bytes;
  if (size != 1 || !t.complete || t.stop.stop_requested() || n > limit - bytes.size())
    return 0;
  try {
    const auto need = bytes.size() + n;
    if (need > bytes.capacity())
      bytes.reserve(std::min(limit, std::max(need, bytes.capacity() * 2)));
    const auto* first = reinterpret_cast<const std::uint8_t*>(ptr);
    bytes.insert(bytes.end(), first, first + n);
  } catch (...) {
    return 0;
  }
  return n;
}

} // namespace

std::expected<Response, std::string>
get(const Endpoint& endpoint, std::string_view path, std::stop_token stop) {
  if (stop.stop_requested()) return std::unexpected("cancelled");
  static const Library library;
  if (!library.available()) return std::unexpected("HTTP transport unavailable");
  const char* scheme = endpoint.secure ? "https" : "http";
  std::string url = std::string(scheme) + "://" + endpoint.host + ":" + std::to_string(endpoint.port);
  url.append(path);
  Transfer transfer{stop, {}};
  transfer.response.headers.reserve(max_headers);
  void* context = &transfer;
  char accept[] = "Accept: image/png";
  char encoding[] = "Accept-Encoding: identity";
  curl_slist identity{encoding, nullptr};
  curl_slist headers{accept, &identity};

  // A fresh easy handle has no cookie engine, credentials, shared connection
  // pool or stale connection to retry. Keep all borrowed storage alive longer.
  std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> request(curl_easy_init(), curl_easy_cleanup);
  const auto set = [&](CURLoption option, auto value) {
    return curl_easy_setopt(request.get(), option, value) == CURLE_OK;
  };
  if (!request ||
      !set(CURLOPT_URL, url.c_str()) ||
      !set(CURLOPT_PROTOCOLS_STR, scheme) ||
      !set(CURLOPT_HTTP_VERSION, static_cast<long>(CURL_HTTP_VERSION_1_1)) ||
      !set(CURLOPT_HTTPGET, 1L) ||
      !set(CURLOPT_USERAGENT, "CGPUI-Maps/1") ||
      !set(CURLOPT_HTTPHEADER, &headers) ||
      !set(CURLOPT_HTTP_CONTENT_DECODING, 0L) ||
      !set(CURLOPT_PROXY, "") ||
      !set(CURLOPT_FOLLOWLOCATION, 0L) ||
      !set(CURLOPT_DISALLOW_USERNAME_IN_URL, 1L) ||
      !set(CURLOPT_NETRC, static_cast<long>(CURL_NETRC_IGNORED)) ||
      !set(CURLOPT_HTTPAUTH, static_cast<long>(CURLAUTH_NONE)) ||
      !set(CURLOPT_SSL_VERIFYPEER, 1L) ||
      !set(CURLOPT_SSL_VERIFYHOST, 2L) ||
      !set(CURLOPT_NOSIGNAL, 1L) ||
      !set(CURLOPT_TIMEOUT_MS, static_cast<long>(timeout_ms)) ||
      !set(CURLOPT_MAXFILESIZE_LARGE, static_cast<curl_off_t>(detail::max_tile_bytes)) ||
      !set(CURLOPT_HEADERFUNCTION, header) || !set(CURLOPT_HEADERDATA, context) ||
      !set(CURLOPT_WRITEFUNCTION, body) || !set(CURLOPT_WRITEDATA, context) ||
      !set(CURLOPT_XFERINFOFUNCTION, progress) || !set(CURLOPT_XFERINFODATA, context) ||
      !set(CURLOPT_NOPROGRESS, 0L))
    return std::unexpected("HTTP setup failed");

  if (stop.stop_requested()) return std::unexpected("cancelled");
  const auto result = curl_easy_perform(request.get());
  if (stop.stop_requested()) return std::unexpected("cancelled");
  long status = 0;
  // Truncated fixed-length responses fail the transfer. The shared policy
  // also checks the raw length fields against the delivered body.
  if (result != CURLE_OK || !transfer.complete ||
      curl_easy_getinfo(request.get(), CURLINFO_RESPONSE_CODE, &status) != CURLE_OK || status != 200)
    return std::unexpected("HTTP tile request failed");
  return std::move(transfer.response);
}

} // namespace cgpui::maps::http
