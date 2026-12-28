#include "../maps_scene/runner.hpp"
#include "survey.hpp"

#include <iostream>
#include <memory>
#include <string_view>

int main(int argc, char** argv) try {
  using namespace cgpui;
  if ((argc != 4 && argc != 5) || std::string_view(argv[2]) != "--attribution" ||
      (argc == 5 && std::string_view(argv[4]) != "--night")) {
    std::cerr << "Usage: lab_maps_vector XYZ_DIRECTORY --attribution CREDIT [--night]\n";
    return 2;
  }
  lab::maps::Scene scene(std::make_shared<maps::VectorSource>(argv[1], argv[3], lab::maps::survey(argc == 5)));
  return lab::maps::run(scene, "CGPUI   /   Vector map");
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 2;
}
