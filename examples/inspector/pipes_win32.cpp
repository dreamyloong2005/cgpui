#include "pipes_io.hpp"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <algorithm>

namespace inspector {
namespace {
bool endpoint(HANDLE handle) {
  return handle != INVALID_HANDLE_VALUE && handle != GetStdHandle(STD_INPUT_HANDLE) &&
         handle != GetStdHandle(STD_OUTPUT_HANDLE) && handle != GetStdHandle(STD_ERROR_HANDLE) &&
         GetFileType(handle) == FILE_TYPE_PIPE;
}
} // namespace

bool PipeIO::open(std::uintptr_t input, std::uintptr_t output) {
  const auto in = reinterpret_cast<HANDLE>(input), out = reinterpret_cast<HANDLE>(output);
  // CreatePipe's byte-mode handles: one exclusive reader and one write-only endpoint.
  DWORD mode = PIPE_READMODE_BYTE | PIPE_NOWAIT;
  if (!endpoint(in) || !endpoint(out) ||
      !PeekNamedPipe(in, nullptr, 0, nullptr, nullptr, nullptr) ||
      PeekNamedPipe(out, nullptr, 0, nullptr, nullptr, nullptr) ||
      !SetNamedPipeHandleState(out, &mode, nullptr, nullptr) ||
      !SetHandleInformation(in, HANDLE_FLAG_INHERIT, 0) ||
      !SetHandleInformation(out, HANDLE_FLAG_INHERIT, 0)) return false;
  input_ = input;
  output_ = output;
  return true;
}

PipeIO::~PipeIO() {
  if (input_) CloseHandle(reinterpret_cast<HANDLE>(input_));
  if (output_) CloseHandle(reinterpret_cast<HANDLE>(output_));
}

int PipeIO::read(char* buffer, std::size_t capacity) const {
  const auto in = reinterpret_cast<HANDLE>(input_);
  DWORD available{}, received{};
  if (!PeekNamedPipe(in, nullptr, 0, nullptr, &available, nullptr))
    return GetLastError() == ERROR_BROKEN_PIPE ? -1 : -2;
  if (!available) return 0;
  const auto count = std::min(available, static_cast<DWORD>(capacity));
  if (!ReadFile(in, buffer, count, &received, nullptr)) return -2;
  if (!received) return -1;
  return static_cast<int>(received);
}

bool PipeIO::write(const void* data, std::size_t size, const std::atomic_bool& active) const {
  const auto out = reinterpret_cast<HANDLE>(output_);
  auto* next = static_cast<const char*>(data);
  while (size && active) {
    DWORD sent{};
    if (!WriteFile(out, next, static_cast<DWORD>(size), &sent, nullptr)) return false;
    // A full PIPE_NOWAIT byte pipe can accept zero bytes. Never flush or wait for a reader on exit.
    if (!sent) Sleep(1);
    next += sent;
    size -= sent;
  }
  return !size;
}

} // namespace inspector
#endif
