#pragma once

#include "cgpui/media/session.hpp"

#include <condition_variable>
#include <mutex>
#include <thread>

namespace cgpui::media {

namespace detail {
struct Stream;
struct Request {
  std::uint64_t version = 0, generation = 0, source = 0, output_epoch = 0;
  std::filesystem::path path;
  std::shared_ptr<const OpenOutput> output;
  std::stop_source cancel;
  Time target{};
  bool active = false, play = false, muted = false;
  bool suspended = false, retain_decoder = false;
  float volume = 1, rate = 1;
};
} // namespace detail

struct MediaSession::State {
  State(OpenDecoder decoder, OpenOutput output);
  ~State();

  OpenDecoder decode;
  std::mutex mutex;
  std::condition_variable changed;
  detail::Request request;
  Playback visible;
  std::size_t stale = 0;
  bool quit = false;
  std::jthread worker;

  void run();
  void start(std::filesystem::path file, Time target, bool autoplay);
  void park(const detail::Request& job, std::unique_ptr<detail::Stream>& stream);
  void notify();
  bool switch_output(std::shared_ptr<const OpenOutput> next);
  void replace(std::unique_lock<std::mutex>& lock, Time target);
  bool playable() const;
};

} // namespace cgpui::media
