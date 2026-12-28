#include "cgpui/maps/http.hpp"

#include <iostream>
#include <stdexcept>
#include <string>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui::maps;

bool rejected(HttpGrant grant) {
  try {
    HttpSource source(std::move(grant));
    return false;
  } catch (const std::invalid_argument&) { return true; }
}
} // namespace

int main() {
  constexpr auto tls = TileAccess::https, local = TileAccess::loopback_test;
  constexpr char url[] = "https://cdn-1.tiles.example/xyz_v2/static.1/";
  CHECK(rejected({url, "Dataset", 300})); // default deny
  CHECK(rejected({url, "Dataset", 300, local}));
  CHECK(rejected({url, "Dataset", 0, tls}));
  CHECK(rejected({url, "Dataset", 86401, tls}));
  for (const auto* invalid : {"", "   ", "bad\rname", "bad\tname", "\xff"})
    CHECK(rejected({url, invalid, 30, tls}));
  for (const auto* invalid : {"", "http://cdn.example/", "https://x/", "https://cdn.example",
      "https://127.0.0.1/", "https://[::1]/", "https://127.1/", "https://-bad.example/",
      "https://a..example/", "https://user@cdn.example/", "https://cdn.example:443/",
      "https://cdn.example/?a=b/", "https://cdn.example/#data/", "https://cnn.example//",
      "https://bad.example/../", "https://cdn.example/%2e/", "https://cdn.example/./",
      "https://cdn.example/x\\y/", "https://cdn.example/a b/", "https://cdn.example/a\r\n/"})
    CHECK(rejected({invalid, "Dataset", 1, tls}));
  for (const auto* invalid : {"http://localhost:1080/", "http://127.0.0.1:80/",
      "http://127.0.0.1:01100/", "http://127.0.0.1:65536/", "http://127.0.0.1:/",
      "http://127.0.0.1:1234@outside/", "http://127.0.0.1:1090/?foo/"})
    CHECK(rejected({invalid, "Local test", 30, local}));
  CHECK(rejected({"http://127.0.0.1:1024/", "Dataset", 300, tls}));
  CHECK(!rejected({"http://127.0.0.1:1024/", "Local test", 1, local}));
  CHECK(!rejected({"http://127.0.0.1:65535/", "Local test", 1, local}));

  // The only public-origin loads below must fail before touching a transport.
  const HttpSource source({url, "Dataset", 86400, tls});
  CHECK(source.attribution() == "Dataset" && source.policy().lifetime_seconds == 86400);
  CHECK(!source.policy().prefetch);
  const HttpSource neighbours({url, "Dataset", 2, tls, true});
  CHECK(neighbours.policy().prefetch);
  std::stop_source stop;
  stop.request_stop();
  const auto cancelled = source.load({3, 7, 1}, stop.get_token());
  CHECK(!cancelled && cancelled.error() == "cancelled");
  const auto outside = source.load({3, 8, 1}, {});
  CHECK(!outside && outside.error() == "invalid XYZ address");
  return 0;
}
