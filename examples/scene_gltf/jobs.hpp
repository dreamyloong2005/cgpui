#pragma once

#include "cgpui/resources/queue.hpp"
#include "cgpui/scene3d/model.hpp"

#include <functional>
#include <optional>

namespace cgpui { struct WindowRuntimeContext; }

namespace lab::model {

using Model = cgpui::scene3d::PreparedModel;
using LoadResult = cgpui::Result<Model::Handle>;
using Load = std::function<LoadResult(std::stop_token)>;

// One active worker plus one latest request. No worker holds a view pointer.
// Requests may move between windows in one runtime; the last one owns redraw.
class ModelJobs {
 public:
  ModelJobs();
  ~ModelJobs();
  ModelJobs(const ModelJobs&) = delete;
  ModelJobs& operator=(const ModelJobs&) = delete;
  void replace(const cgpui::WindowRuntimeContext& cx, Load load);
  void cancel();
  std::optional<LoadResult> take();
  cgpui::resources::QueueStats stats() const;

 private:
  struct State;
  std::shared_ptr<State> state_;
};

} // namespace lab::model
