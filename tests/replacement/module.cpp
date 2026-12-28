// Only the opt-in test executable loads this sibling build artifact. Not a
// plugin search path: never resolve a user argument, cwd or environment path.
#include "module.hpp"

#include <array>
#include <bit>
#include <filesystem>

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#else
#include <dlfcn.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif
#endif

namespace replacement {
namespace {
namespace fs = std::filesystem;

fs::path executable() {
#if defined(_WIN32)
  std::array<wchar_t, 32768> path{};
  const auto size = GetModuleFileNameW(nullptr, path.data(), DWORD(path.size()));
  return size && size < path.size() ? fs::path(path.data()) : fs::path{};
#elif defined(__APPLE__)
  std::array<char, 4096> path{};
  auto size = static_cast<std::uint32_t>(path.size());
  if (_NSGetExecutablePath(path.data(), &size)) return {};
  return path.data();
#else
  std::error_code ec;
  return fs::read_symlink("/proc/self/exe", ec);
#endif
}
} // namespace

std::uint64_t process_id() {
#if defined(_WIN32)
  return GetCurrentProcessId();
#else
  return getpid();
#endif
}

std::optional<Logic> load_fixture() {
  const auto self = executable();
  if (!self.is_absolute() || self.parent_path().filename() != "tests-replacement") return {};
  const auto dir = self.parent_path().parent_path() / "progress-logic";
#if defined(_WIN32)
  const auto path = dir / "lab_progress_v2.dll";
#elif defined(__APPLE__)
  const auto path = dir / "liblab_progress_v2.dylib";
#else
  const auto path = dir / "liblab_progress_v2.so";
#endif
  std::error_code ec;
  if (fs::canonical(path, ec) != path || ec || !fs::is_regular_file(path, ec)) return {};
#if defined(_WIN32)
  auto handle = LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
  if (!handle) return {};
  std::shared_ptr<const void> image(handle, [](HMODULE h) { FreeLibrary(h); });
  const auto symbol = [&](const char* name) { return GetProcAddress(handle, name); };
#else
  auto* handle = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
  if (!handle) return {};
  std::shared_ptr<const void> image(handle, [](void* h) { dlclose(h); });
  const auto symbol = [&](const char* name) { return dlsym(handle, name); };
#endif
  // The query itself has a fixed ABI. Check it before invoking any operation.
  using Query = std::uint32_t (*)() noexcept;
  const auto abi = std::bit_cast<Query>(symbol("cgpui_progress_abi"));
  if (!abi || abi() != progress_abi) return {};
  const auto revision = std::bit_cast<Query>(symbol("cgpui_progress_revision"));
  const auto next = std::bit_cast<Step>(symbol("cgpui_progress_next"));
  if (!revision || !next) return {};
  return Logic{progress_abi, revision(), next, std::move(image)};
}
} // namespace replacement
