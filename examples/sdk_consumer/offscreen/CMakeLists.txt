# Standalone, installed SDK only:
# cmake -S . -B build -Dcgpui_DIR=<sdk>/lib/cmake/cgpui -DCMAKE_BUILD_TYPE=Release
# cmake --build build --config Release
# ctest --test-dir build -C Release --output-on-failure
cmake_minimum_required(VERSION 3.21)
project(cgpui_offscreen_consumers LANGUAGES CXX)

set(parts scene_pass scene3d scene_gltf image_filter mesh_pass compute render_graph
          native_pass native_vulkan external_vulkan)
if(WIN32)
  set(platform windows)
  list(APPEND parts native_dx12 external_dx12)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  set(platform linux)
else()
  message(FATAL_ERROR "Offscreen SDK samples require Windows or Linux")
endif()

# Do not fall back to an unrelated package on the host when a prefix is
# incomplete. Find the config before creating targets so it can select /MD.
if(cgpui_DIR)
  set(config_dir "${cgpui_DIR}")
elseif(CMAKE_PREFIX_PATH)
  set(config_dir "${CMAKE_PREFIX_PATH}/lib/cmake/cgpui")
else()
  message(FATAL_ERROR "Set cgpui_DIR or CMAKE_PREFIX_PATH to one extracted SDK")
endif()
if(NOT EXISTS "${config_dir}/cgpuiConfig.cmake")
  message(FATAL_ERROR "Missing cgpuiConfig.cmake in ${config_dir}")
endif()
find_package(cgpui 0.1 CONFIG REQUIRED COMPONENTS ${parts} PATHS "${config_dir}" NO_DEFAULT_PATH)
if(NOT "${cgpui_PLATFORM}" STREQUAL "${platform}")
  message(FATAL_ERROR "Expected a ${platform} SDK, found ${cgpui_PLATFORM}")
endif()
if(WIN32 AND NOT CMAKE_MSVC_RUNTIME_LIBRARY STREQUAL "MultiThreadedDLL")
  message(FATAL_ERROR "Match the Windows SDK's /MD runtime in every configuration")
endif()

enable_testing()
function(offscreen_consumer name)
  set(target sdk_${name}_consumer)
  add_executable(${target} main.cpp)
  foreach(part IN LISTS ARGN)
    if(NOT cgpui_${part}_FOUND OR NOT TARGET cgpui::${part})
      message(FATAL_ERROR "Missing required SDK component: ${part}")
    endif()
    string(TOUPPER "${part}" feature)
    target_compile_definitions(${target} PRIVATE "SAMPLE_${feature}=1")
    target_link_libraries(${target} PRIVATE cgpui::${part})
  endforeach()
  add_test(NAME ${name} COMMAND ${target})
  set_tests_properties(${name} PROPERTIES TIMEOUT 30)
endfunction()

# Name only direct dependencies: the installed targets must supply the rest.
foreach(part IN LISTS parts)
  offscreen_consumer(${part} ${part})
endforeach()
offscreen_consumer(graph_pipeline render_graph image_filter compute)
offscreen_consumer(vulkan_interop native_vulkan external_vulkan)
if(WIN32)
  offscreen_consumer(dx12_interop native_dx12 external_dx12)
endif()
