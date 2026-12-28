#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace inspector {

// The explicitly launched tool owns these two inherited endpoints. Poll on the UI thread.
class Pipes {
 public:
  Pipes();
  ~Pipes();
  [[nodiscard]] bool open(std::string_view read, std::string_view write);
  [[nodiscard]] bool connected() const;
  [[nodiscard]] bool clean_eof() const;
  void close();
  // Before creating an application only. Never block a running UI loop.
  [[nodiscard]] std::optional<std::string> first_frame();
  [[nodiscard]] std::optional<std::string> receive();
  // Enqueue the one outstanding reply. Destruction cancels any unfinished output.
  [[nodiscard]] bool send(std::string header, std::vector<std::uint8_t> payload = {});

 private:
  struct State;
  std::unique_ptr<State> state_;
};

} // namespace inspector
