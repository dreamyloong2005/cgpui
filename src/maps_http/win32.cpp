#include "http_internal.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>

#include <algorithm>
#include <chrono>
#include <memory>

namespace cgpui::maps::http {
namespace {

using Handle = std::unique_ptr<void, decltype(&WinHttpCloseHandle)>;

bool set(HINTERNET handle, DWORD option, DWORD value) {
  return WinHttpSetOption(handle, option, &value, sizeof(value)) != FALSE;
}

bool configure(HINTERNET session) {
  // CONNECT_RETRIES counts the initial attempt; zero means unlimited.
  WINHTTP_FAILED_CONNECTION_RETRIES retries{};
  return WinHttpSetTimeouts(session, timeout_ms, timeout_ms, timeout_ms, timeout_ms) &&
         set(session, WINHTTP_OPTION_CONNECT_RETRIES, 1) &&
         WinHttpSetOption(session, WINHTTP_OPTION_FAILED_CONNECTION_RETRIES, &retries, sizeof(retries)) &&
         set(session, WINHTTP_OPTION_ENABLE_HTTP_PROTOCOL, 0);
}

bool restrict_request(HINTERNET request, bool secure) {
  constexpr DWORD disabled = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION |
                             WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_KEEP_ALIVE;
  return set(request, WINHTTP_OPTION_DISABLE_FEATURE, disabled) &&
         set(request, WINHTTP_OPTION_AUTOLOGON_POLICY, WINHTTP_AUTOLOGON_SECURITY_LEVEL_HIGH) &&
         set(request, WINHTTP_OPTION_DECOMPRESSION, 0) &&
         set(request, WINHTTP_OPTION_MAX_RESPONSE_HEADER_SIZE, max_headers) &&
         (!secure || WinHttpSetOption(request, WINHTTP_OPTION_CLIENT_CERT_CONTEXT, WINHTTP_NO_CLIENT_CERT_CONTEXT, 0));
}

bool read_headers(HINTERNET request, std::string& headers) {
  DWORD status = 0, size = sizeof(status);
  if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                           nullptr, &status, &size, nullptr) || status != 200)
    return false;

  // Successful string queries report bytes excluding the terminating NUL.
  wchar_t raw[max_headers + 1];
  size = sizeof(raw);
  if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_RAW_HEADERS_CRLF, nullptr, raw, &size, nullptr) ||
      size > max_headers * sizeof(wchar_t) || size % sizeof(wchar_t))
    return false;
  headers.reserve(size / sizeof(wchar_t));
  for (const wchar_t c : std::wstring_view(raw, size / sizeof(wchar_t))) {
    if (c == 0 || c > 127) return false;
    headers.push_back(static_cast<char>(c));
  }
  return headers.starts_with("HTTP/") && headers.ends_with("\r\n\r\n");
}

} // namespace

std::expected<Response, std::string>
get(const Endpoint& endpoint, std::string_view path, std::stop_token stop) {
  // WinHTTP's synchronous timeouts apply per operation. Cancellation and
  // the aggregate deadline are observed between calls, not during a block.
  using Clock = std::chrono::steady_clock;
  const auto deadline = Clock::now() + std::chrono::milliseconds(timeout_ms);
  const auto interrupted = [&]() -> const char* {
    if (stop.stop_requested()) return "cancelled";
    return Clock::now() >= deadline ? "HTTP timeout" : nullptr;
  };
  if (const auto* reason = interrupted()) return std::unexpected(reason);
  Handle session(WinHttpOpen(L"CGPUI-Maps/1", WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0), WinHttpCloseHandle);
  if (!session || !configure(session.get())) return std::unexpected("HTTP setup failed");
  const std::wstring host(endpoint.host.begin(), endpoint.host.end());
  Handle connection(WinHttpConnect(session.get(), host.c_str(), static_cast<INTERNET_PORT>(endpoint.port), 0),
                    WinHttpCloseHandle);
  if (!connection) return std::unexpected("HTTP setup failed");
  const std::wstring resource(path.begin(), path.end());
  const wchar_t* accept[] = {L"image/png", nullptr};
  const DWORD flags = endpoint.secure ? WINHTTP_FLAG_SECURE : 0;
  Handle request(WinHttpOpenRequest(connection.get(), L"GET", resource.c_str(), L"HTTP/1.1",
                                    nullptr, accept, flags), WinHttpCloseHandle);
  if (!request || !restrict_request(request.get(), endpoint.secure)) return std::unexpected("HTTP setup failed");

  if (const auto* reason = interrupted()) return std::unexpected(reason);
  const auto sent = WinHttpSendRequest(request.get(), L"Accept-Encoding: identity\r\n", static_cast<DWORD>(-1),
                                       nullptr, 0, 0, 0);
  if (const auto* reason = interrupted()) return std::unexpected(reason);
  if (!sent) return std::unexpected("HTTP tile request failed");
  const auto received = WinHttpReceiveResponse(request.get(), nullptr);
  if (const auto* reason = interrupted()) return std::unexpected(reason);
  Response response;
  if (!received || !read_headers(request.get(), response.headers))
    return std::unexpected("HTTP tile request failed");

  // Reject oversized fixed lengths before allocating; shared policy checks
  // the raw fields too (including duplicate or ambiguous framing).
  ULONGLONG length = 0;
  DWORD size = sizeof(length);
  const auto fixed = WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER64,
                                         nullptr, &length, &size, nullptr);
  if (!fixed && GetLastError() != ERROR_WINHTTP_HEADER_NOT_FOUND) return std::unexpected("invalid HTTP length");
  if (fixed && length > detail::max_tile_bytes) return std::unexpected("HTTP tile too large");
  const auto limit = fixed ? static_cast<std::size_t>(length) : detail::max_tile_bytes;
  auto& bytes = response.bytes;
  std::uint8_t chunk[8192];
  for (;;) {
    if (const auto* reason = interrupted()) return std::unexpected(reason);
    DWORD count = 0;
    const auto want = std::min(sizeof(chunk), limit - bytes.size() + 1);
    const auto ok = WinHttpReadData(request.get(), chunk, static_cast<DWORD>(want), &count);
    if (const auto* reason = interrupted()) return std::unexpected(reason);
    if (!ok) return std::unexpected("HTTP tile read failed");
    if (!count) break;
    if (count > limit - bytes.size()) return std::unexpected("HTTP tile too large");
    const auto need = bytes.size() + count;
    if (need > bytes.capacity())
      bytes.reserve(fixed ? limit : std::min(limit, std::max(need, bytes.capacity() * 2)));
    bytes.insert(bytes.end(), chunk, chunk + count);
  }
  if (fixed && bytes.size() != limit) return std::unexpected("truncated HTTP tile");
  return response;
}

} // namespace cgpui::maps::http
