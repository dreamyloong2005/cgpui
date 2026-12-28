#pragma once

namespace native_probe {

enum class Result { pending, passed, failed };

// A capture or an injected event can synchronously finish another window's
// frame. Only the outer callback owns the tickets; it must recheck them
// before returning pending. Ignore any queued redraws after the first verdict.
class Frames {
 public:
  template <typename Step>
  bool finished_now(Step step) {
    if (busy_ || result_ != Result::pending) return false;
    busy_ = true;
    result_ = step();
    busy_ = false;
    return result_ != Result::pending;
  }

  bool passed() const { return result_ == Result::passed; }

 private:
  bool busy_ = false;
  Result result_ = Result::pending;
};

} // namespace native_probe
