find_package(cgpui 0.1 CONFIG REQUIRED COMPONENTS charts markdown raster)

function(cgpui_content_sample part)
  add_executable(sdk_${part}_consumer "${CMAKE_CURRENT_LIST_DIR}/${part}.cpp")
  target_link_libraries(sdk_${part}_consumer PRIVATE ${ARGN})
  add_test(NAME ${part} COMMAND sdk_${part}_consumer)
  set_tests_properties(${part} PROPERTIES TIMEOUT 30)
endfunction()

# The chart consumers must get the raster implementation transitively.
foreach(part IN ITEMS charts markdown raster)
  cgpui_content_sample(${part} cgpui::${part})
endforeach()
cgpui_content_sample(notebook cgpui::charts cgpui::markdown)
