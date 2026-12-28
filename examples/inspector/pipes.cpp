#include "pipes.hpp"
#include "pipes_io.hpp"

#include <charconv>
#include <chrono>
#include <system_error>
#include <thread>
#include <utility>

namespace inspector {
namespace {
constexpr std::size_t max_line = 512;

bool endpoint(std::string_view text, std::uintptr_t& value) {
  if (text.empty()) return false;
  const auto* end = text.data() + text.size();
  const auto result = std::from_chars(text.data(), end, value);
  return result.ec == std::errc{} && result.ptr == end && value > 2;
}
} // namespace

struct Pipes::State {
  PipeIO io;
  std::atomic_bool active{true}, sending{false};
  std::thread writer;
  std::string request, header;
  std::vector<std::uint8_t> payload;
  bool awaiting = false;
  bool clean_eof = false;
  std::chrono::steady_clock::time_point write_deadline;

  ~State() {
    active = false;
    sending = true;
    sending.notify_one();
    if (writer.joinable()) writer.join();
  }

  // The UI owns header and payload until it publishes sending=true. No response queue.
  void run() {
    while (active) {
      sending.wait(false);
      if (!active) return;
      const auto bytes = std::move(payload); // Release image storage when this reply finishes.
      if (!io.write(header.data(), header.size(), active) ||
          !io.write(bytes.data(), bytes.size(), active)) {
        active = false;
        return;
      }
      sending = false;
    }
  }
};

Pipes::Pipes() = default;
Pipes::~Pipes() = default;

bool Pipes::open(std::string_view read, std::string_view write) {
  std::uintptr_t input{}, output{};
  if (state_ || !endpoint(read, input) || !endpoint(write, output) || input == output) return false;
  auto state = std::make_unique<State>();
  if (!state->io.open(input, output)) return false;
  try {
    state->writer = std::thread(&State::run, state.get());
  } catch (const std::system_error&) {
    return false;
  }
  state_ = std::move(state);
  return true;
}

bool Pipes::connected() const { return state_ && state_->active; }
bool Pipes::clean_eof() const { return state_ && state_->clean_eof; }
void Pipes::close() { state_.reset(); }

std::optional<std::string> Pipes::first_frame() {
  using namespace std::chrono;
  const auto deadline = steady_clock::now() + seconds(10);
  while (connected() && steady_clock::now() < deadline) {
    if (auto line = receive()) return line;
    if (connected()) std::this_thread::sleep_for(milliseconds(5));
  }
  return {};
}

std::optional<std::string> Pipes::receive() {
  if (!connected()) return {};
  auto& state = *state_;
  // The caller may have received the last byte while the writer is still
  // publishing completion. Only check for clean EOF after that handoff.
  if (state.sending) {
    if (std::chrono::steady_clock::now() >= state.write_deadline) state.active = false;
    return {};
  }
  if (!state.request.ends_with('\n')) {
    char buffer[max_line + 1];
    const int count = state.io.read(buffer, sizeof(buffer) - state.request.size());
    if (count < 0 || (count && state.awaiting)) {
      state.clean_eof = count == -1 && state.request.empty() && !state.awaiting;
      state.active = false;
      return {};
    }
    for (int i = 0; i < count; ++i) {
      const char c = buffer[i];
      if (c == '\n' && i + 1 == count) {
        state.request += c;
      } else if (c < ' ' || c > '~' || state.request.size() == max_line) {
        state.active = false;
        return {};
      } else {
        state.request += c;
      }
    }
  }
  if (!state.request.ends_with('\n')) return {};
  state.request.pop_back();
  state.awaiting = true;
  return std::exchange(state.request, {});
}

bool Pipes::send(std::string header, std::vector<std::uint8_t> payload) {
  if (!connected() || !state_->awaiting) return false;
  if (header.empty() || header.size() > 2048 || header.find_first_of("\r\n\0", 0, 3) != std::string::npos ||
      payload.size() > 16 * 1024 * 1024) return false;
  header += " " + std::to_string(payload.size()) + "\n";
  if (header.size() > 2048) return false;
  state_->header = std::move(header);
  state_->payload = std::move(payload);
  state_->awaiting = false;
  state_->write_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
  state_->sending = true;
  state_->sending.notify_one();
  return true;
}

} // namespace inspector
