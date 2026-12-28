#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace inspector {

class PipeIO {
 public:
  PipeIO() = default;
  PipeIO(const PipeIO&) = delete;
  PipeIO& operator=(const PipeIO&) = delete;
  ~PipeIO();
  bool open(std::uintptr_t input, std::uintptr_t output);
  // 0 = no data yet, -1 = EOF, -2 = transport error.
  int read(char* buffer, std::size_t capacity) const;
  bool write(const void* data, std::size_t size, const std::atomic_bool& active) const;

 private:
  std::uintptr_t input_ = 0;
  std::uintptr_t output_ = 0;
};

} // namespace inspector
