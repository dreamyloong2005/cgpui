#include "core_probe.h"

#include "cgpui/core/asset_cache_key.hpp"

#include <exception>
#include <thread>
#include <typeinfo>

namespace {
struct ProbeException final : std::exception {};

int check_core() {
  using namespace cgpui;
  const auto key = make_asset_cache_key({1}, "mobile/./probe", AssetCacheKind::bytes);
  if (!key || key->path != "mobile/probe" || key->stable_hash() != 0x58f9b31e64e0538bULL) {
    return 1;
  }
  const auto rejected = make_asset_cache_key({1}, "../probe", AssetCacheKind::bytes);
  if (rejected || rejected.error().code != ErrorCode::invalid_argument) return 2;

  // Deliberately exercise unwinding and dynamic type information in the target runtime.
  try {
    throw ProbeException{};
  } catch (const std::exception& caught) {
    return typeid(caught) == typeid(ProbeException) ? 0 : 3;
  }
}
} // namespace

int cgpui_mobile_probe(void) {
  int status = 4;
  try {
    std::thread worker([&] {
      try {
        status = check_core();
      } catch (...) {
        status = 5;
      }
    });
    worker.join();
  } catch (...) {
    return 6;
  }
  return status;
}
