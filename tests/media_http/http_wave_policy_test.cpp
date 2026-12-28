#include "cgpui/media/http_wave.hpp"
#include "../../src/media/http_range/http_internal.hpp"

#include <iostream>

namespace {
using namespace cgpui::media;
using http_range::Content;
using http_range::max_headers;
using http_range::request_headers;
using namespace std::string_literals;
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

auto endpoint(std::string_view url, WaveAccess access) {
  return http_range::endpoint(url, access, Content::wave);
}

auto parse(std::string_view headers, std::size_t bytes) {
  return http_range::parse(headers, bytes, Content::wave);
}

constexpr auto https = WaveAccess::https;
constexpr auto local = WaveAccess::loopback_test;
constexpr auto fixture = "http://127.0.0.1:1024/sync.wav";

bool endpoints() {
  const std::string origin = "https://media-1.example.invalid";
  const auto url = origin + "/audio/Set_1/a-b.WAV";
  const auto host = endpoint(url, https);
  CHECK(host && host->secure && host->port == 443 && host->host == "media-1.example.invalid");
  const auto avi = http_range::endpoint(url, https, Content::avi);
  CHECK(avi && avi->content == Content::avi && host->content == Content::wave);
  CHECK(!http_range::endpoint(url, https, static_cast<Content>(99)));
  CHECK(host->path == "/audio/Set_1/a-b.WAV");
  CHECK(endpoint(url, WaveAccess::denied) == std::unexpected(Error::unavailable));
  CHECK(!endpoint(url, local) && !endpoint(fixture, https) && !endpoint(fixture, WaveAccess::denied));
  CHECK(!endpoint(url, static_cast<WaveAccess>(99)));
  for (const unsigned port : {1024u, 65535u}) {
    const auto server = endpoint("http://127.0.0.1:" + std::to_string(port) + "/sync.wav", local);
    CHECK(server && !server->secure && server->port == port && server->host == "127.0.0.1");
    CHECK(server->path == "/sync.wav");
  }
  for (auto port : {"", "0", "80", "1023", "01024", "+1024", "1024x", "65536", "4294967296"})
    CHECK(!endpoint("http://127.0.0.1:"s + port + "/sync.wav", local));
  for (auto server : {"localhost", "127.0.0.2", "127.1", "[::1]", "127.0.0.1:1024@other.invalid"})
    CHECK(!endpoint("http://"s + server + ":1024/sync.wav", local));
  for (auto name : {"localhost", "127.0.0.1", "a.0", "a..b", "-a.b", "a-.b", "a.b.", ".a.b", "a_a.b",
                    "a.b:443", "a.b:8443", "user:pass@a.b", "a.b@c.d", "a%2eb.c", "a.b\t", "a.b\\c.d"})
    CHECK(!endpoint("https://"s + name + "/sync.wav", https));
  CHECK(!endpoint("https://" + std::string(64, 'a') + ".invalid/file", https));
  CHECK(!endpoint("http://example.invalid/sync.wav", https));
  for (const auto& path : {""s, "/"s, "//x"s, "/x/"s, "/a//b"s, "/."s, "/../a"s, "/a/./b"s, "/a/.."s,
                           "/a b"s, "/x?value=1"s, "/x#fragment"s, "/a%2fb"s, "/%2e%2e/"s, "/x\\y"s,
                           "/a\r\nX: b"s, "/a\0b"s, "/a\x7f"s, "/a\x80"s}) {
    CHECK(!endpoint(origin + path, https));
    CHECK(!endpoint("http://127.0.0.1:8080" + path, local));
  }
  const auto limit = origin + "/" + std::string(2048 - origin.size() - 1, 'a');
  CHECK(endpoint(limit, https) && !endpoint(limit + "x", https));
  return true;
}

bool grants() {
  // Never open a valid live grant. No DNS, sockets or permission from the environment.
  HttpWaveGrant grant;
  grant.url = fixture;
  grant.bytes = 2048;
  grant.etag = "\"wav-v1\"";
  CHECK(open_http_wave(grant) == std::unexpected(Error::unavailable));
  grant.access = https;
  CHECK(open_http_wave(grant) == std::unexpected(Error::unsupported));
  grant.access = local;
  std::stop_source cancel;
  cancel.request_stop();
  CHECK(open_http_wave(grant, cancel.get_token()) == std::unexpected(Error::cancelled));
  grant.revoked = cancel.get_token();
  CHECK(open_http_wave(grant) == std::unexpected(Error::cancelled));
  CHECK(request_headers(0, 44, grant.etag) ==
        "Range: bytes=0-43\r\nIf-Match: \"wav-v1\"\r\nAccept-Encoding: identity\r\n");
  CHECK(request_headers(4294967294ULL, 8, "\"tag\"") ==
        "Range: bytes=4294967294-4294967301\r\nIf-Match: \"tag\"\r\nAccept-Encoding: identity\r\n");
  return true;
}

bool responses() {
  const std::string status = "HTTP/1.1 206 Partial Content\r\n";
  const std::string length = "cOnTeNt-LeNgTh:  8  \r\n";
  const std::string type = "Content-Type: AuDiO/WaV\r\n";
  const std::string extent = "content-Range: bytes 44-51/2048\r\n";
  const std::string tag = "ETAG: \"Tag-1\"\r\n";
  const auto fields = length + type + extent + tag;
  const auto base = status + fields;
  const auto full = base + "\r\n";
  CHECK(!http_range::parse(full, 8, Content::avi));
  for (auto mime : {"video/x-msvideo", "VIDEO/vnd.AVI", "video/avi"}) {
    const auto raw = status + length + "Content-Type: " + mime + "\r\n" + extent + tag + "\r\n";
    CHECK(http_range::parse(raw, 8, Content::avi) && !parse(raw, 8));
  }
  const auto good = parse(full, 8);
  CHECK(good && good->status == 206 && good->written == 8 && good->identity_encoding);
  CHECK(good->etag == "\"Tag-1\"" && good->first == 44 && good->last == 51 && good->total == 2048);
  for (const auto mime : {"audio/x-wav", "AUDIO/WAVE"})
    CHECK(parse(status + tag + "content-type:" + mime + "\r\nContent-Encoding: IdEnTiTy\r\n" + extent + length + "\r\n", 8));
  const auto maximum = status + type + tag + "Content-Length: 65536\r\nContent-Range: bytes 0-65535/65536\r\n\r\n";
  CHECK(parse(maximum, 65536));
  CHECK(!parse(full, 0) && !parse(full, 7) && !parse(full, 9));
  CHECK(!parse(status + type + tag + "Content-Length: 65537\r\nContent-Range: bytes 0-65536/65537\r\n\r\n", 65537));
  const auto padded = base + "X: " + std::string(max_headers - base.size() - 7, 'a');
  CHECK(parse(padded + "\r\n\r\n", 8) && !parse(padded + "a\r\n\r\n", 8));
  const auto bad = [](const std::string& raw) { return parse(raw, 8) == std::unexpected(Error::corrupt); };
  for (auto line : {"HTTP/1.1 200 OK", "HTTP/1.1 302 Found", "HTTP/1.1 416 Range Not Satisfiable",
                    "HTTP/1.1 2060 Wrong", "HTTP/1.0 206 Partial", "HTTP/2 206 Partial", "HTTP/1.1 206 \t"})
    CHECK(bad(line + "\r\n"s + fields + "\r\n"));
  CHECK(bad(base) && bad(base + "\n") && bad(full + full) && bad(full + "body"));
  for (const auto& required : {length, type, extent, tag}) {
    CHECK(bad(std::string(full).erase(full.find(required), required.size())));
    CHECK(bad(base + required + "\r\n"));
  }
  for (auto extra : {"Content-Length: 8", "etag: \"other\"", "Content-Encoding: gzip", "Location: /other",
                     "Content-Encoding: identity\r\nCONTENT-ENCODING: identity", "Transfer-Encoding: chunked",
                     "Trailer: ETag", "X: header\nfold", " Bad: folded", "X : space", "invalid"})
    CHECK(bad(base + extra + "\r\n\r\n"));
  for (auto range : {"bytes */2048", "bytes 44-51/*", "bytes 44-51/51", "bytes 44-52/2048", "bytes 51-44/2048",
                     "bytes 044-51/2048", "bytes 44-51/2048, 52-53/2048", "bytes 44-51/18446744073709551616",
                     "bytes 44-/2048", "bytes 44-51", "bytes 44/2048", "items 44-51/2048"})
    CHECK(bad(status + length + tag + type + "Content-Range: " + range + "\r\n\r\n"));
  for (auto size : {"+8", "08", "8x", "18446744073709551616", "8, 8"})
    CHECK(bad(status + tag + extent + type + "Content-Length: " + size + "\r\n\r\n"));
  for (auto value : {"unquoted", "W/\"weak\"", "\"\"", "\"interrupted"})
    CHECK(bad(status + length + type + extent + "ETag: " + value + "\r\n\r\n"));
  CHECK(bad(status + length + type + extent + "ETag: \"" + std::string(127, 'x') + "\"\r\n\r\n"));
  CHECK(bad(status + length + tag + extent + "Content-Type: multipart/byteranges\r\n\r\n"));
  return true;
}
} // namespace

int main() {
  if (!endpoints() || !grants() || !responses()) return 1;
  std::cout << "HTTP WAVE policy: endpoint, range and response checks OK (no network)\n";
  return 0;
}
