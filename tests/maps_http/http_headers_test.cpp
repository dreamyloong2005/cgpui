#include "../../src/maps_http/http_internal.hpp"

#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using cgpui::maps::http::cacheable;
  const std::string head = "HTTP/1.1 200 OK\r\nContent-Type: Image/PNG\r\nContent-Length: 123\r\n";
  const std::string control = "CACHE-CONTROL: public, Max-Age=60, immutable\r\n";
  const auto ok = head + control;
  CHECK(cacheable(ok + "\r\n", 123, 60));
  CHECK(cacheable(ok + "Age: 30\r\nContent-Encoding: identity\r\n\r\n", 123, 30));
  CHECK(!cacheable(ok + "Age: 31\r\n\r\n", 123, 30));
  CHECK(!cacheable(ok + "\r\n", 123, 61));
  CHECK(!cacheable(ok + "\r\n", 122, 59));
  CHECK(!cacheable(ok + "\r\n", 124, 59));
  CHECK(!cacheable(head + "\r\n", 123, 30));
  CHECK(!cacheable(ok, 123, 30));
  CHECK(!cacheable(ok + "X: " + std::string(16384, 'a') + "\r\n\r\n", 123, 30));
  for (auto extra : {"Content-Type: image/png", "Content-Length: 123", "Content-Encoding: gzip",
       "Content-Range: bytes 0-122/500", "Transfer-Encoding: chunked", "Pragma: no-cache",
       "Age: -1", "Age: 10\r\nage: 0", "Age: 999999999999999", "Vary: Accept-Encoding",
       "Set-Cookie: ignored", "cache-control: private", "cache-control: max-age=60",
       "Cache-Control: no-store", "Cache-Control: no-cache", " max-age=99", "X: v\nbad"})
    CHECK(!cacheable(ok + extra + "\r\n\r\n", 123, 30));
  for (auto directive : {"max-age=+30", "max-age=30s", "max-age=", "max-age=4294967296",
                         "max-age=30,no-store", "public", "max-age=30, ", "max-age=30, max-age=31"})
    CHECK(!cacheable(head + "Cache-Control: " + directive + "\r\n\r\n", 123, 30));
  return 0;
}
