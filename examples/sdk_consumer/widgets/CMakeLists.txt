# Each executable names just its direct dependencies. In particular, the
# DataGrid target must supply the viewport library transitively.
find_package(cgpui 0.1 CONFIG REQUIRED COMPONENTS dock dates data_grid viewport)

function(cgpui_widget_sample part)
  add_executable(sdk_${part}_consumer "${CMAKE_CURRENT_LIST_DIR}/${part}.cpp")
  target_link_libraries(sdk_${part}_consumer PRIVATE ${ARGN})
  add_test(NAME ${part} COMMAND sdk_${part}_consumer)
  set_tests_properties(${part} PROPERTIES TIMEOUT 30)
endfunction()

foreach(part IN ITEMS dock dates data_grid viewport)
  cgpui_widget_sample(${part} cgpui::${part})
endforeach()
cgpui_widget_sample(workspace cgpui::dock cgpui::dates cgpui::data_grid)
