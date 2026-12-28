# CGPUI SDK consumer sample: configure with
#   cmake -S . -B build -Dcgpui_DIR=<sdk>/lib/cmake/cgpui
#   cmake --build build --config <Debug|Release>
# Match the SDK to Debug or Release; both set the /MD CRT in cgpuiConfig.cmake.
cmake_minimum_required(VERSION 3.21)
project(cgpui_sdk_consumer LANGUAGES CXX)

find_package(cgpui 0.1 REQUIRED CONFIG)
add_executable(sdk_consumer main.cpp)
target_link_libraries(sdk_consumer PRIVATE cgpui::cgpui)

# A separate process verifies the installed observation API without GUI tooling.
add_executable(sdk_observation_consumer observation.cpp)
target_link_libraries(sdk_observation_consumer PRIVATE cgpui::cgpui)
enable_testing()
add_test(NAME observation COMMAND sdk_observation_consumer)
set_tests_properties(observation PROPERTIES TIMEOUT 30)

option(CGPUI_SDK_TEST_TOOLS "Exercise the optional development components" OFF)
if(CGPUI_SDK_TEST_TOOLS)
  find_package(cgpui 0.1 CONFIG REQUIRED COMPONENTS devtools ui_testing)
  foreach(part IN ITEMS devtools ui_testing)
    add_executable(sdk_${part}_consumer ${part}.cpp)
    target_link_libraries(sdk_${part}_consumer PRIVATE cgpui::${part})
    add_test(NAME ${part} COMMAND sdk_${part}_consumer)
    set_tests_properties(${part} PROPERTIES TIMEOUT 30)
  endforeach()
  add_executable(sdk_tools_consumer tools.cpp)
  target_link_libraries(sdk_tools_consumer PRIVATE cgpui::devtools cgpui::ui_testing)
  add_test(NAME tools COMMAND sdk_tools_consumer)
  set_tests_properties(tools PROPERTIES TIMEOUT 30)
endif()

option(CGPUI_SDK_TEST_WIDGETS "Exercise the optional workspace widgets" OFF)
if(CGPUI_SDK_TEST_WIDGETS)
  include(widgets/CMakeLists.txt)
endif()

option(CGPUI_SDK_TEST_CONTENT "Exercise the optional content components" OFF)
if(CGPUI_SDK_TEST_CONTENT)
  include(content/CMakeLists.txt)
endif()
