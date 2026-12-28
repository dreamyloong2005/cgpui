#include "runtime_state_structure_checks.hpp"

#include <iostream>

int main() {
  using namespace runtime_state_structure;
  try {
    const std::filesystem::path root{CGPUI_SOURCE_ROOT};
    const auto ready = read(root, "src/ui/runtime_ready_work.cpp");
    limit(ready, 55, "src/ui/runtime_ready_work.cpp");
    tokens(ready, {"RuntimeScheduleState::has_ready_work(", "child_redraws_", "deferred_callbacks_",
                   "next_frame_redraw_requested_", "dispatching_followup_", "timers_", "tasks_mutex_",
                   "task_completion_queue_", "async_io_registry_->has_completions()",
                   "cross_thread_entity_queue_->has_operations()"}, "ready work snapshot");
    for (const auto* invalid : {"take_operations(", "take_completions(", "handle_wakeup(",
                                "request_wakeup(", "request_redraw(", "sync_platform_time("})
      require(!has(ready, invalid), "readiness checks must neither dispatch nor consume work");
    for (const auto* path : {"src/ui/runtime_run.cpp", "src/ui/test_context_scheduling.cpp"}) {
      const auto source = read(root, path);
      require(has(source, "RuntimeScheduleState::has_ready_work(") &&
                  !has(source, "task_completion_queue_") && !has(source, "cross_thread_entity_queue_"),
              "startup and test pumping must share the private scheduling predicate");
    }
    require(has(read(root, "src/ui/runtime_state_scheduling_internal.hpp"), "static bool has_ready_work(") &&
                !has(read(root, "include/cgpui/ui/window_runtime.hpp"), "has_ready_work("),
            "ready work belongs to private scheduling state");
    const auto tasks = read(root, "src/ui/runtime_tasks.cpp");
    const auto producer = tasks.substr(tasks.find("bool WindowRuntime::complete_task("),
        tasks.find("void WindowRuntime::drain_task_completions(") - tasks.find("bool WindowRuntime::complete_task("));
    require(has(producer, "application_.request_wakeup()") && !has(producer, "request_platform_wakeup(") &&
                !has(producer, "windows.window_") && !has(producer, "should_quit_"),
            "a producer cannot read UI lifecycle fields while posting task completions");
    require(has(read(root, "tests/ui/mcpp.toml"), "window_runtime_ready_work_test.cpp") &&
                has(read(root, "tests/architecture/mcpp.toml"), "runtime_ready_work_structure_test.cpp"),
            "register both ready work tests");
    const auto child_header = read(root, "src/ui/runtime_child_redraws_internal.hpp");
    const auto child_source = read(root, "src/ui/runtime_child_redraws.cpp");
    limit(child_header, 45, "private child frame state");
    limit(child_source, 65, "child frame batches");
    tokens(child_header, {"class ChildRedraws", "std::vector<WindowRuntimeId>"}, "child redraw requests");
    for (const auto* forbidden : {"WindowRuntimeRecord", "PlatformWindow", "ViewContext", "request_redraw(",
                                  "Renderer", "std::function"})
      require(!has(child_header, forbidden) && !has(child_source, forbidden),
              "child redraw batches hold IDs only; dispatch belongs in window scheduling");
    tokens(child_source, {"ChildRedraws::Frame::Frame(", "ChildRedraws::begin_batch()", "batch_.swap(next_)"},
           "frame scope and wake batch");
    tokens(read(root, "src/ui/runtime_window_scheduling.cpp"),
           {"children.enqueue(", "dispatch_child_redraws(", "child_redraws_.begin_batch()",
            "find_window_runtime_record(id)", "child_redraws_.end_batch()"}, "addressed redraw dispatch");
    require(has(read(root, "src/ui/runtime_scheduling.cpp"), "dispatch_child_redraws(*this)") &&
                has(read(root, "src/ui/runtime_window_frame_results.cpp"), "ChildRedraws::Frame") &&
                has(read(root, "src/ui/runtime_window_shutdown.cpp"), "child_redraws_.clear()") &&
                has(read(root, "tests/ui/mcpp.toml"), "window_runtime_child_frame_chain_test.cpp"),
            "the root wake dispatches one child batch; child frames consume it before user callbacks");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
