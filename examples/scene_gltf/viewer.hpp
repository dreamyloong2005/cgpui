#pragma once

#include "jobs.hpp"
#include "cgpui/scene3d/view.hpp"
#include "cgpui/ui/view.hpp"

#include <filesystem>
#include <string>

namespace lab::model {

using Meshes = std::vector<cgpui::scene3d::Mesh>;
cgpui::Result<Meshes> read_model(const std::filesystem::path& path,
                                  const std::filesystem::path& binary = {}, std::stop_token stop = {});
LoadResult prepare_preview(Meshes meshes, std::stop_token stop = {});

struct Source {
  std::filesystem::path file, buffer;
};

class Viewer final : public cgpui::View {
 public:
  explicit Viewer(Source source = {});
  bool prepare(Meshes meshes);
  void open(Source source, const cgpui::WindowRuntimeContext& cx);
  bool loading() const;
  bool failed() const;
  cgpui::AnyElement render(cgpui::ViewContext& cx) override;
  cgpui::EventResult handle_event(const cgpui::PlatformEvent&, const cgpui::ViewContext&) override;
  void paint(cgpui::PaintList& list, cgpui::Size size) override;

  cgpui::scene3d::SceneView model{{0x47320001}};
  bool ready = false;

 private:
  bool focus_ = true;
  std::string stats_;
  ModelJobs jobs_;
  Source pending_;
  std::string status_;
  bool loading_ = false, failed_ = false;
  bool install(Model::Handle prepared);
  void receive();
  bool switch_event(const cgpui::PlatformEvent&, const cgpui::WindowRuntimeContext&);
};

} // namespace lab::model
