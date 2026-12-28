#include "http_internal.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>

#include <algorithm>
#include <chrono>
#include <memory>
#include <optional>

namespace cgpui::media::http_range {
namespace {

using Handle = std::unique_ptr<void, decltype(&WinHttpCloseHandle)>;

bool set(HINTERNET handle, DWORD option, DWORD value) {
  return WinHttpSetOption(handle, option, &value, sizeof(value)) != FALSE;
}

bool configure(HINTERNET session) {
  // CONNECT_RETRIES includes the initial attempt; zero means unlimited.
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

Result<RangeReply> response_headers(HINTERNET request, std::size_t expected, Content content) {
  DWORD status = 0, size = sizeof(status);
  if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                           nullptr, &status, &size, nullptr) || status != 206)
    return std::unexpected(Error::corrupt);

  // Successful string queries report bytes excluding the terminating NUL.
  wchar_t wide[max_headers + 1];
  size = sizeof(wide);
  if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_RAW_HEADERS_CRLF, nullptr, wide, &size, nullptr) ||
      size > max_headers * sizeof(wchar_t) || size % sizeof(wchar_t))
    return std::unexpected(Error::corrupt);
  std::string raw;
  raw.reserve(size / sizeof(wchar_t));
  for (const auto c : std::wstring_view(wide, size / sizeof(wchar_t))) {
    if (!c || c > 127) return std::unexpected(Error::corrupt);
    raw.push_back(static_cast<char>(c));
  }
  if (!raw.starts_with("HTTP/1.1 206 ") || !raw.ends_with("\r\n\r\n")) return std::unexpected(Error::corrupt);
  // Require the declared length and framing before accepting any PCM.
  // The caller still has to prove that exactly this many bytes arrived.
  return parse(raw, expected, content);
}

} // namespace

Result<RangeReply> get(const Endpoint& server, std::uint64_t first, std::span<std::uint8_t> destination,
                       std::string_view etag, std::stop_token stop) {
  // Synchronous WinHTTP bounds each operation. Observe the overall deadline
  // and cooperative stop between calls, not by closing a handle in use.
  using Clock = std::chrono::steady_clock;
  const auto deadline = Clock::now() + std::chrono::milliseconds(timeout_ms);
  const auto interrupted = [&]() -> std::optional<Error> {
    if (stop.stop_requested()) return Error::cancelled;
    if (Clock::now() >= deadline) return Error::io;
    return {};
  };
  if (auto error = interrupted()) return std::unexpected(*error);
  Handle session(WinHttpOpen(L"CGPUI-Media/1", WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0), WinHttpCloseHandle);
  if (!session || !configure(session.get())) return std::unexpected(Error::io);
  const std::wstring host(server.host.begin(), server.host.end());
  Handle connection(WinHttpConnect(session.get(), host.c_str(), static_cast<INTERNET_PORT>(server.port), 0),
                    WinHttpCloseHandle);
  if (auto error = interrupted()) return std::unexpected(*error);
  if (!connection) return std::unexpected(Error::io);
  const std::wstring path(server.path.begin(), server.path.end());
  const wchar_t* accept[] = {server.content == Content::avi ? L"video/x-msvideo" : L"audio/wav", nullptr};
  const DWORD flags = server.secure ? WINHTTP_FLAG_SECURE : 0;
  Handle request(WinHttpOpenRequest(connection.get(), L"GET", path.c_str(), L"HTTP/1.1",
                                    nullptr, accept, flags), WinHttpCloseHandle);
  if (!request || !restrict_request(request.get(), server.secure)) return std::unexpected(Error::io);

  const auto headers = request_headers(first, destination.size(), etag);
  const std::wstring wide(headers.begin(), headers.end());
  if (auto error = interrupted()) return std::unexpected(*error);
  const auto sent = WinHttpSendRequest(request.get(), wide.c_str(), static_cast<DWORD>(wide.size()),
                                       nullptr, 0, 0, 0);
  if (auto error = interrupted()) return std::unexpected(*error);
  if (!sent) return std::unexpected(Error::io);
  const auto received = WinHttpReceiveResponse(request.get(), nullptr);
  const auto reason = received ? ERROR_SUCCESS : GetLastError();
  if (auto error = interrupted()) return std::unexpected(*error);
  if (!received) {
    if (reason == ERROR_WINHTTP_HEADER_SIZE_OVERFLOW || reason == ERROR_WINHTTP_INVALID_SERVER_RESPONSE ||
        reason == ERROR_WINHTTP_HEADER_COUNT_EXCEEDED) return std::unexpected(Error::corrupt);
    return std::unexpected(Error::io);
  }
  auto reply = response_headers(request.get(), destination.size(), server.content);
  if (!reply) return reply;

  std::size_t written = 0;
  for (;;) {
    if (auto error = interrupted()) return std::unexpected(*error);
    const auto remaining = destination.size() - written;
    std::uint8_t extra{};
    auto* out = remaining ? destination.data() + written : &extra;
    const auto want = remaining ? std::min<std::size_t>(remaining, 8192) : 1;
    DWORD count = 0;
    const auto ok = WinHttpReadData(request.get(), out, static_cast<DWORD>(want), &count);
    if (auto error = interrupted()) return std::unexpected(*error);
    if (!ok) return std::unexpected(Error::io);
    if (count > remaining || (!count && remaining)) return std::unexpected(Error::corrupt);
    if (!count) return reply;
    written += count;
  }
}

} // namespace cgpui::media::http_range
