#include "r3_structure.hpp"

namespace {
using namespace r3_structure;
const std::string http = "src/media/http_range/";

void ownership() {
  check("mcpp.toml", {"\"packages/media-http-range\"", "\"packages/media-http-wave\"", "\"packages/media-http-avi\"",
        "\"tests/media_http\"", "\"tests/media_http_avi\""});
  const std::string manifest = "packages/media-http-range/mcpp.toml";
  check(manifest, {"[targets.cgpui_media_http_range]", "cgpui.media =", "cgpui.media-byte-range =",
        http + "grant.cpp", http + "endpoint.cpp", http + "headers.cpp"},
        {"cgpui.maps", "cgpui.ui", "cgpui.app", "cgpui.renderer", "cgpui.media-player", "tests/", "*.cpp",
         "media-range", "media-http-wave", "media-http-avi", "media-avi", "media-mjpeg"});
  const auto text = read(manifest);
  const auto win = text.find("[target.'cfg(os = \"windows\")'.build]");
  const auto posix = text.find("[target.'cfg(any(os = \"linux\", os = \"macos\"))'.build]");
  if (win == text.npos || posix == text.npos) throw std::runtime_error("missing HTTP platform sections");
  const auto section = [&](std::size_t first) {
    const auto end = text.find("\n[", first);
    return text.substr(first, end - first);
  };
  for (const auto* token : {"media/http_range/win32.cpp", "winhttp.lib"})
    if (!section(win).contains(token) || text.find(token) != text.rfind(token))
      throw std::runtime_error("WinHTTP must be Windows-only");
  for (const auto* token : {"media/http_range/curl.cpp", "-lcurl"})
    if (!section(posix).contains(token) || text.find(token) != text.rfind(token))
      throw std::runtime_error("curl must be Linux/macOS-only");
  for (const std::string name : {"packages/media", "packages/media-player", "packages/media-range",
                                 "packages/media-avi", "packages/media-byte-range", "packages/media-range-avi",
                                 "packages/media-mjpeg", "tests/media_range_avi",
                                 "packages/app", "examples/studio", "examples/media", "tests/media_range"})
    check(name + "/mcpp.toml", {}, {"media-http-", "media/http_", "media/**", "winhttp.lib", "-lcurl"});
  for (const std::string kind : {"wave", "avi"}) {
    const bool wave = kind == "wave";
    const auto path = "src/media/http_" + kind + "/open_http_" + kind + ".cpp";
    check("packages/media-http-" + kind + "/mcpp.toml", {"[targets.cgpui_media_http_" + kind + "]",
          "cgpui.media =", "cgpui.media-http-range =", wave ? "cgpui.media-range =" : "cgpui.media-range-avi =", path},
          {wave ? "media-range-avi" : "media-range =", wave ? "media-http-avi" : "media-http-wave", "media/http_range/",
           "media-byte-range", "media-mjpeg", "media-player", "cgpui.renderer", "cgpui.app", "cgpui.ui",
           "cgpui.maps", "tests/", "ldflags", "*.cpp"});
    read(path, 40);
    check(path, {"open_http_" + kind + "(", "http_range::authorize(", "Content::" + kind, "open_range_" + kind + "("},
          {"parse(", "HTTP/1.1", "AudioBlock", "public Decoder", "Content-Range", "curl", "WinHttp",
           "http_internal.hpp", "windows.h", "fstream", "filesystem", "reader_internal.hpp",
           "media/player.hpp", "media/session.hpp", "cgpui/maps/", "cgpui/renderer/", "cgpui/ui/", "examples/", "tests/",
           wave ? "Content::avi" : "Content::wave", wave ? "open_range_avi(" : "open_range_wave("});
  }
}

void leaves() {
  for (const std::string kind : {"range", "wave", "avi"}) {
    const auto header = "cgpui/media/http_" + kind + ".hpp";
    const auto test = "media_http_" + kind + "_header_cleanliness";
    const auto path = "tests/header_cleanliness/" + test + ".cpp";
    read("include/" + header, 50);
    check("include/" + header, {}, {"return ", "internal.hpp", "range_wave.hpp", "range_avi.hpp", "windows.h",
          "winhttp", "curl/", "filesystem", "media/session.hpp", "cgpui/ui/", "cgpui/maps/", "cgpui/renderer/"});
    check(path, {"#include \"" + header + "\""});
    check("tests/header_cleanliness/mcpp.toml", {"\"" + test + ".cpp\""});
    check("scripts/ci/architecture-header-targets.txt", {test + "|" + path});
  }
  check("include/cgpui/media/http_range.hpp", {"media/decoder.hpp", "HttpRangeAccess::denied", "loopback_test",
        "struct HttpRangeGrant", "std::stop_token revoked"},
        {"open_http_", "media/http_wave.hpp", "media/http_avi.hpp"});
  check("include/cgpui/media/http_wave.hpp", {"media/http_range.hpp", "using WaveAccess = HttpRangeAccess",
        "using HttpWaveGrant = HttpRangeGrant", "open_http_wave("}, {"open_http_avi("});
  check("include/cgpui/media/http_avi.hpp", {"media/http_range.hpp", "open_http_avi("}, {"open_http_wave("});
  check("scripts/ci/architecture-header-targets.txt",
        {"media_http_structure_test|tests/architecture/ownership/media_http_structure_test.cpp"});
}

void policy() {
  for (const auto& file : fs::directory_iterator(root / http)) {
    const auto name = file.path().filename().string();
    const auto path = http + name;
    read(path, name.ends_with(".hpp") ? 90 : 165);
    check(path, {}, {"fstream", "filesystem", "cgpui/maps/", "cgpui/ui/", "media/session.hpp",
                     "media/player.hpp", "cgpui/renderer/", "examples/", "tests/", "reader_internal.hpp",
                     "open_http_", "open_range_", "range_avi.hpp", "range_wave.hpp"});
    if (name != "win32.cpp") check(path, {}, {"windows.h", "winhttp.h", "WinHttp", "WINHTTP_"});
    if (name != "curl.cpp") check(path, {}, {"curl/", "curl_easy_", "CURLOPT_"});
  }
  read("src/media/http_grant_internal.hpp", 90);
  check("src/media/http_grant_internal.hpp", {"media/http_range.hpp", "media/byte_range.hpp",
        "enum class Content", "Result<RangeGrant> authorize("}, {"return ", "curl/", "windows.h", "open_range_"});
  check(http + "http_internal.hpp", {"http_grant_internal.hpp", "max_headers = 16384",
        "timeout_ms = 5000", "struct Endpoint", "Result<RangeReply> get(", "request_headers("}, {"return "});
  check(http + "grant.cpp", {"authorize(", "endpoint(", "get(", "grant.revoked", "stop.stop_requested()"},
        {"parse(", "HTTP/1.1", "AudioBlock", "public Decoder", "Content-Range"});
  check(http + "endpoint.cpp", {"HttpRangeAccess::https", "HttpRangeAccess::loopback_test", "https://",
        "http://127.0.0.1:", "port = 443", "port < 1024", "port > 65535", "domain(", "resource("},
        {"get(", "parse("});
  check(http + "headers.cpp", {"request_headers(", "Range: bytes=", "If-Match:", "Accept-Encoding: identity",
        "parse(", "HTTP/1.1 206 ", "max_headers", "content-range", "content-length", "count != written",
        "etag", "content-encoding", "transfer-encoding", "location", "audio/wav", "video/x-msvideo",
        "content == Content::wave", "content == Content::avi"},
        {"get(", "endpoint("});
}

void transports() {
  for (const std::string name : {"win32.cpp", "curl.cpp"})
    check(http + name, {"server.content == Content::avi", "video/x-msvideo", "audio/wav"});
  check(http + "win32.cpp", {"WINHTTP_ACCESS_TYPE_NO_PROXY", "WINHTTP_FLAG_SECURE",
        "WINHTTP_DISABLE_COOKIES", "WINHTTP_DISABLE_AUTHENTICATION", "WINHTTP_DISABLE_REDIRECTS",
        "WINHTTP_DISABLE_KEEP_ALIVE", "WINHTTP_AUTOLOGON_SECURITY_LEVEL_HIGH", "WINHTTP_NO_CLIENT_CERT_CONTEXT",
        "WINHTTP_OPTION_CONNECT_RETRIES, 1", "WINHTTP_OPTION_FAILED_CONNECTION_RETRIES",
        "WINHTTP_OPTION_MAX_RESPONSE_HEADER_SIZE, max_headers", "WINHTTP_OPTION_DECOMPRESSION, 0",
        "WinHttpSetTimeouts(", "stop.stop_requested()", "request_headers(", "WinHttpSendRequest(",
        "WINHTTP_QUERY_RAW_HEADERS_CRLF", "status != 206", "parse(", "WinHttpReadData(", "count > remaining"},
        {"SECURITY_FLAG_IGNORE", "WinHttpSetCredentials(", "WINHTTP_ACCESS_TYPE_DEFAULT_PROXY"});
  check(http + "curl.cpp", {"CURL_VERSION_ASYNCHDNS", "CURLOPT_PROTOCOLS_STR", "CURLOPT_RANGE",
        "If-Match:", "Accept-Encoding: identity", "CURLOPT_PROXY, \"\"", "CURLOPT_FOLLOWLOCATION, 0L",
        "CURLOPT_DISALLOW_USERNAME_IN_URL, 1L", "CURLAUTH_NONE", "CURL_NETRC_IGNORED",
        "CURLOPT_SSL_VERIFYPEER, 1L", "CURLOPT_SSL_VERIFYHOST, 2L", "CURLOPT_HTTP_CONTENT_DECODING, 0L",
        "CURLOPT_HTTP_TRANSFER_DECODING, 0L", "CURLOPT_TIMEOUT_MS", "CURLOPT_MAXFILESIZE_LARGE",
        "CURLOPT_XFERINFOFUNCTION", "stop.stop_requested()", "curl_easy_perform(", "status != 206",
        "max_headers", "transfer.written != destination.size()", "parse("},
        {"CURLOPT_COOKIE", "CURLOPT_USERPWD", "CURLOPT_PROXYUSERPWD"});
}

void loopback() {
  check("tests/media_http/mcpp.toml", {"cgpui.media-http-wave =", "http_wave_policy_test.cpp",
        "http_wave_loopback_test.cpp"}, {"media-player", "media-win32", "media-pulse", "media-coreaudio",
                                         "renderer", "media-http-avi"});
  check("tests/media_http_avi/mcpp.toml", {"cgpui.media-http-avi =", "http_avi_loopback_test.cpp"},
        {"media-player", "media-win32", "media-pulse", "media-coreaudio", "renderer", "media-http-wave"});
  read("tests/support/media_loopback_origin.hpp", 90);
  check("tests/support/media_loopback_origin.hpp", {"loopback_origin(", "http://127.0.0.1:", "1024", "65535"},
        {"https://", "0.0.0.0", "getenv("});
  for (const std::string name : {"media_http/http_wave_policy", "media_http/http_wave_loopback",
                                 "media_http_avi/http_avi_loopback"}) {
    const auto path = "tests/" + name + "_test.cpp";
    read(path, 165);
    check(path, {}, {"WinHttp", "curl_easy_", "http_range::get(", "getenv("});
    if (name.ends_with("loopback"))
      check(path, {"loopback_test", "media_test::loopback_origin(base)"},
            {"Access::https", "https://", "http_internal.hpp"});
  }
  check("scripts/ci/media_range_loopback.py", {"('127.0.0.1', 0)", "NO_PROXY", "server.authority",
        "If-Match", "Range", "Accept-Encoding", "'Accept': self.content_type", "Authorization", "Cookie", "timeout=60",
        "server.received != len(requests)", "count(marker) != 1", "SKIP:"},
        {"0.0.0.0", "https://", "urlopen(", "shell=True"});
  for (const std::string kind : {"wave", "avi"})
    check("scripts/ci/media_" + kind + "_loopback.py",
          {"media_range_loopback", "MARKER", "REQUESTS", kind == "wave" ? "/ok.wav" : "/ok.avi",
           kind == "wave" ? "content_type = 'audio/wav'" : "content_type = 'video/x-msvideo'"},
          {"0.0.0.0", "https://", "urlopen(", "shell=True"});
}
} // namespace

int main() try {
  r3_structure::read("tests/architecture/ownership/media_http_structure_test.cpp", 165);
  ownership();
  leaves();
  policy();
  transports();
  loopback();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
