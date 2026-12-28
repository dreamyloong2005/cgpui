#include "../maps_scene/runner.hpp"
#include "cgpui/maps/archive.hpp"

#include <iostream>
#include <memory>
#include <string_view>

int main(int argc, char** argv) try {
  using namespace cgpui;
  using lab::maps::Scene;
  std::unique_ptr<Scene> scene;
  if (argc == 1) scene = std::make_unique<Scene>();
  else if (argc == 5 && std::string_view(argv[1]) == "--tiles" && std::string_view(argv[3]) == "--attribution")
    scene = std::make_unique<Scene>(std::make_shared<maps::DirectorySource>(argv[2], argv[4]));
  else if (argc == 5 && std::string_view(argv[1]) == "--archive" && std::string_view(argv[3]) == "--attribution")
    scene = std::make_unique<Scene>(std::make_shared<maps::ArchiveSource>(argv[2], argv[4]));
  else {
    std::cerr << "Usage: lab_maps [(--tiles XYZ_DIRECTORY | --archive XYZ_ZIP) --attribution CREDIT]\n";
    return 2;
  }
  return lab::maps::run(*scene, "CGPUI   /   Offline map");
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 2;
}
