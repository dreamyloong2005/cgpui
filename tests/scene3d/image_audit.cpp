#include "image_audit.hpp"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <thread>

namespace lab::scene3d::probe {

ImageAudit::ImageAudit() : retired_(std::make_shared<std::array<RetireCount, 3>>()) {
  if (current) error_ = true;
  else current = this;
}

ImageAudit::~ImageAudit() {
  if (current == this) current = nullptr;
}

void ImageAudit::native_texture(Kind kind, void* texture) noexcept {
  const auto i = static_cast<unsigned>(kind);
  if (!texture || !mark_texture(texture, {retired_, &(*retired_)[i]})) error_ = true;
  else ++created_[i];
}

void ImageAudit::vulkan_memory(Kind kind, std::uint64_t key, bool allocated) noexcept {
  const auto i = static_cast<unsigned>(kind);
  auto& slots = keys_[i];
  if (!key) { error_ = true; return; }
  if (allocated) {
    for (const auto& keys : keys_)
      if (std::ranges::find(keys, key) != keys.end()) { error_ = true; return; }
    const auto free = std::ranges::find(slots, 0);
    if (free == slots.end()) { error_ = true; return; }
    *free = key;
    ++created_[i];
  } else {
    const auto found = std::ranges::find(slots, key);
    if (found == slots.end()) { error_ = true; return; }
    *found = 0;
    ++(*retired_)[i];
  }
}

bool ImageAudit::matches(Counts expected) const {
  if (!error_ && created_ == expected) return true;
  std::cerr << "scene3d.images expected=" << expected[0] << ',' << expected[1] << ',' << expected[2]
            << " created=" << created_[0] << ',' << created_[1] << ',' << created_[2]
            << " observer_error=" << error_ << '\n';
  return false;
}

bool ImageAudit::sample(std::string_view stage, unsigned cycle, bool drained) const {
  using namespace std::chrono_literals;
  const auto counts = [&] {
    return Counts{(*retired_)[0].load(), (*retired_)[1].load(), (*retired_)[2].load()};
  };
  // Only wait at explicit retirement checkpoints, never on every allocation.
  const auto deadline = std::chrono::steady_clock::now() + 2s;
  while (drained && counts() != created_ && std::chrono::steady_clock::now() < deadline)
    std::this_thread::sleep_for(2ms);
  const auto retired = counts();
  bool ok = !error_ && (!drained || retired == created_);
  std::cout << "scene3d.images stage=" << stage << " cycle=" << cycle;
  constexpr const char* names[] = {"color", "depth", "atlas"};
  for (unsigned i = 0; i < created_.size(); ++i) {
    std::cout << ' ' << names[i] << "_created=" << created_[i] << ' ' << names[i] << "_retired=" << retired[i];
    if (retired[i] > created_[i]) ok = false;
    if (!drained && retired[i] == created_[i]) ok = false;
  }
  std::cout << " ok=" << ok << std::endl;
  return ok;
}

#if !defined(_WIN32) && !defined(__APPLE__)
bool mark_texture(void*, std::shared_ptr<RetireCount>) noexcept { return false; }
#endif

} // namespace lab::scene3d::probe
