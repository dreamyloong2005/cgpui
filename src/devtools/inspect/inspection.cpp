#include "cgpui/devtools/inspection.hpp"

#include "cgpui/ui/observation/observer.hpp"

namespace cgpui::devtools {
namespace {
using Clock = std::chrono::steady_clock;
using Status = InspectionStatus;

std::shared_ptr<const FrameSample> current(const FrameObserver& observer, WindowRuntimeId id) {
  if (!id.value || observer.status(id) != ObservationStatus::ready) return {};
  const auto frame = observer.latest(id);
  if (!frame || !frame->key.session || !frame->key.generation || frame->key.window != id) return {};
  return frame;
}
} // namespace

InspectionSession::InspectionSession(bool enabled) : status_(enabled ? Status::idle : Status::disabled) {}

InspectionStatus InspectionSession::status() {
  if ((status_ == Status::pending || status_ == Status::active) && Clock::now() >= expires_)
    status_ = Status::expired;
  return status_;
}

bool InspectionSession::request(const FrameObserver& observer, InspectionRequest request) {
  if (status() != Status::idle || request.duration.count() <= 0 || request.duration > std::chrono::seconds(60) ||
      (request.scope != InspectionScope::statistics && request.scope != InspectionScope::tree_and_statistics))
    return false;
  const auto frame = current(observer, request.window);
  if (!frame) return false;
  session_ = frame->key.session;
  generation_ = frame->key.generation;
  request_ = request;
  expires_ = Clock::now() + request.duration;
  status_ = Status::pending;
  return true;
}

bool InspectionSession::approve(const FrameObserver& observer, InspectionRequest confirmed) {
  if (status() != Status::pending) return false;
  if (request_ != confirmed) {
    status_ = Status::denied;
    return false;
  }
  const auto frame = current(observer, request_.window);
  if (!frame || frame->key.session != session_ || frame->key.generation != generation_) {
    status_ = Status::invalidated;
    return false;
  }
  status_ = Status::active;
  return status() == Status::active;
}

std::optional<InspectionSnapshot> InspectionSession::read(const FrameObserver& observer) {
  if (status() != Status::active) return {};
  const auto frame = current(observer, request_.window);
  if (!frame || frame->key.session != session_ || frame->key.generation != generation_) {
    status_ = Status::invalidated;
    return {};
  }
  InspectionSnapshot result{frame->key.present_sequence, frame->statistics.paint_command_count,
                            frame->statistics.submitted_command_count};
  if (request_.scope == InspectionScope::tree_and_statistics) {
    result.nodes.reserve(frame->nodes.size());
    for (const auto& node : frame->nodes)
      result.nodes.push_back({node.parent, node.role});
  }
  if (status() != Status::active) return {};
  return result;
}

void InspectionSession::deny() {
  if (status() == Status::pending) status_ = Status::denied;
}

void InspectionSession::revoke() {
  if (status() == Status::pending || status_ == Status::active) status_ = Status::revoked;
}

void InspectionSession::disconnect() {
  if (status() == Status::idle || status_ == Status::pending || status_ == Status::active)
    status_ = Status::disconnected;
}

} // namespace cgpui::devtools
