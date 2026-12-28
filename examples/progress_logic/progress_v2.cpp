// Trusted fixture for one host-registered operation. No callbacks, ownership
// transfer, constructors or references into the application.
#include <cstdint>

#if defined(_WIN32)
#define PROGRESS_EXPORT extern "C" __declspec(dllexport)
#else
#define PROGRESS_EXPORT extern "C" __attribute__((visibility("default")))
#endif

PROGRESS_EXPORT std::uint32_t cgpui_progress_abi() noexcept { return 1; }
PROGRESS_EXPORT std::uint32_t cgpui_progress_revision() noexcept { return 2; }

PROGRESS_EXPORT std::int32_t cgpui_progress_next(std::int32_t percent) noexcept {
  return percent < 0 ? 0 : percent >= 95 ? 100 : percent + 5;
}
