#pragma once

namespace lab::media::probe {

// Exactly one requested enter / notification followed by one requested
// exit / notification. Neither an early style-mask update nor a stale
// completion from before the key action is evidence for the transition.
class CaptionTransitions {
 public:
  bool request(bool fullscreen) {
    return advance(fullscreen ? Phase::windowed : Phase::full, fullscreen ? Phase::entering : Phase::exiting);
  }

  bool completed(bool fullscreen) {
    return advance(fullscreen ? Phase::entering : Phase::exiting, fullscreen ? Phase::full : Phase::restored);
  }

  bool valid() const { return phase_ != Phase::failed; }
  bool settled(bool fullscreen) const { return phase_ == (fullscreen ? Phase::full : Phase::restored); }

 private:
  enum class Phase { windowed, entering, full, exiting, restored, failed };
  Phase phase_ = Phase::windowed;

  bool advance(Phase expected, Phase next) {
    phase_ = phase_ == expected ? next : Phase::failed;
    return valid();
  }
};

} // namespace lab::media::probe
