#pragma once

#include "../../examples/media/output_monitor.hpp"

#include <atomic>
#include <condition_variable>
#include <semaphore>

namespace output_fixture {
using namespace cgpui::media;
using namespace std::chrono_literals;
using Devices = std::vector<OutputDevice>;

// The producer can advance multiple replies without draining the UI.
// Re-entering wait proves the preceding snapshot has been published.
struct Feed {
  struct Watch final : OutputWatch {
    explicit Watch(Feed& feed) : feed(feed), owner(std::this_thread::get_id()) { ++feed.subscriptions; }
    ~Watch() override {
      if (owner != std::this_thread::get_id()) feed.wrong_thread = true;
      ++feed.retired;
    }
    Result<bool> wait(std::chrono::milliseconds timeout, std::stop_token stop) override {
      if (owner != std::this_thread::get_id()) feed.wrong_thread = true;
      std::unique_lock lock(feed.mutex);
      feed.published.release();
      if (!feed.cv.wait_for(lock, stop, timeout, [&] { return feed.changed; })) {
        if (stop.stop_requested()) return std::unexpected(Error::cancelled);
        return false;
      }
      feed.changed = false;
      if (feed.disconnect) return std::unexpected(Error::unavailable);
      return true;
    }
    Feed& feed;
    std::thread::id owner;
  };

  const std::thread::id ui = std::this_thread::get_id();
  std::mutex mutex;
  std::condition_variable_any cv;
  std::binary_semaphore published{0};
  std::atomic<unsigned> subscriptions{}, snapshots{}, retired{};
  std::atomic<bool> wrong_thread{};
  Devices devices{{"a", "Desk"}, {"b", "Headphones"}};
  bool changed = false, disconnect = false;

  lab::media::OutputSource source(lab::media::NamedOutput open) {
    return {[this] {
      if (std::this_thread::get_id() == ui) wrong_thread = true;
      return std::make_unique<Watch>(*this);
    }, [this] {
      std::lock_guard lock(mutex);
      if (std::this_thread::get_id() == ui || subscriptions != retired + 1) wrong_thread = true;
      ++snapshots;
      return devices;
    }, std::move(open)};
  }

  void send(Devices next, bool offline = false) {
    {
      std::lock_guard lock(mutex);
      devices = std::move(next);
      disconnect = offline;
      changed = true;
    }
    cv.notify_one();
  }
};
} // namespace output_fixture
