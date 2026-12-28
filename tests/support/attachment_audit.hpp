#pragma once

#if defined(_WIN32)
#include "../scene3d/image_audit.hpp" // The native marker outlives its borrowed texture handle.
#endif

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string_view>
#include <thread>

namespace cgpui_test {

// Probe a single renderer, including its destruction. Reject simultaneous
// use of one allocation in two roles, unmatched retirements and empty runs.
template<class Observer, class Kind, std::size_t N>
class AttachmentAudit : private Observer {
  using Counts = std::array<std::uint64_t, N>;
  using Counters = std::array<std::atomic<std::uint64_t>, N>;
  using TextureMarker = bool (*)(void*, std::shared_ptr<std::atomic<std::uint64_t>>) noexcept;
#if defined(_WIN32)
  static constexpr TextureMarker default_marker = lab::scene3d::probe::mark_texture;
#else
  // Only probes with a native marker implementation linked may opt in.
  static constexpr TextureMarker default_marker = nullptr;
#endif
  std::string_view prefix_;
  std::array<std::string_view, N> roles_;
  TextureMarker marker_;
  Counts created_{}, previous_{};
  std::shared_ptr<Counters> retired_ = std::make_shared<Counters>();
  std::array<std::array<std::uint64_t, 8>, N> active_{};
  bool error_ = false;

  void native_texture(Kind kind, void* texture) noexcept override {
    const auto i = static_cast<unsigned>(kind);
    if (i >= N || !texture || !marker_ || !marker_(texture, {retired_, &(*retired_)[i]}))
      error_ = true;
    else ++created_[i];
  }

  void vulkan_memory(Kind kind, std::uint64_t key, bool allocated) noexcept override {
    const auto i = static_cast<unsigned>(kind);
    if (!key || i >= N) { error_ = true; return; }
    auto& keys = active_[i];
    if (allocated) {
      for (const auto& row : active_) {
        if (std::ranges::find(row, key) != row.end()) { error_ = true; return; }
      }
      const auto empty = std::ranges::find(keys, 0);
      if (empty == keys.end()) { error_ = true; return; }
      *empty = key;
      ++created_[i];
    } else {
      const auto old = std::ranges::find(keys, key);
      if (old == keys.end()) { error_ = true; return; }
      *old = 0;
      ++(*retired_)[i];
    }
  }

 public:
  AttachmentAudit(std::string_view prefix, std::array<std::string_view, N> roles,
                  TextureMarker marker = default_marker)
      : prefix_(prefix), roles_(roles), marker_(marker) {
    if (Observer::current) error_ = true;
    else Observer::current = this;
  }
  AttachmentAudit(const AttachmentAudit&) = delete;
  AttachmentAudit& operator=(const AttachmentAudit&) = delete;
  ~AttachmentAudit() {
    if (Observer::current == this) Observer::current = nullptr;
  }

  bool stable(std::uint64_t per_role) const {
    std::cout << prefix_ << ".allocations";
    for (unsigned i = 0; i < N; ++i) std::cout << ' ' << roles_[i] << '=' << created_[i];
    std::cout << " expected=" << per_role << '\n';
    return !error_ && std::ranges::all_of(created_, [&](auto n) { return n == per_role; });
  }

  bool drained(std::string_view stage) {
    using namespace std::chrono_literals;
    const auto read = [&] {
      Counts counts{};
      for (unsigned i = 0; i < N; ++i) counts[i] = (*retired_)[i].load();
      return counts;
    };
    const auto deadline = std::chrono::steady_clock::now() + 2s;
    while (!error_ && read() != created_ && std::chrono::steady_clock::now() < deadline)
      std::this_thread::sleep_for(2ms);
    const auto retired = read();
    bool good = !error_ && retired == created_;
    std::cout << prefix_ << ".retirement stage=" << stage << " retired/created";
    for (unsigned i = 0; i < N; ++i) {
      std::cout << ' ' << roles_[i] << '=' << retired[i] << '/' << created_[i];
      if (created_[i] <= previous_[i]) good = false;
    }
    std::cout << " ok=" << good << '\n';
    previous_ = created_;
    return good;
  }
};

} // namespace cgpui_test
