#pragma once

#include "ledger_source.hpp"
#include "cgpui/data_grid/editor.hpp"
#include "cgpui/data_grid/grid.hpp"
#include "cgpui/ui/task_group.hpp"
#include "cgpui/ui/view.hpp"

#include <functional>
#include <string>

namespace lab::grid {

class LedgerScene final : public cgpui::View {
 public:
  explicit LedgerScene(const std::filesystem::path& path);
  ~LedgerScene() override;
  cgpui::AnyElement render(cgpui::ViewContext& cx) override;
  void paint(cgpui::PaintList& list, cgpui::Size viewport) override;
  cgpui::EventResult handle_event(const cgpui::PlatformEvent& event,
                                  const cgpui::ViewContext& cx) override;
  // Embedded: bind once to the long-lived main window. The visible owner
  // appends the grid, installs its own tree, then calls sync for IME.
  void bind(const cgpui::ViewContext& main, std::function<void()> redraw);
  void append(const cgpui::ViewContext& cx, cgpui::WidgetTreeBuilder& builder,
              cgpui::Rect bounds, bool focus);
  void sync(const cgpui::ViewContext& cx);
  void paint_grid(cgpui::PaintList& list, const cgpui::WorkbenchTheme& theme);
  // Cancel in the current owner's context before transfer or filtering.
  void cancel(const cgpui::ViewContext& cx);
  [[nodiscard]] bool take_cancelled_preedit();
  void filter(std::string value);

  bool settled() const;
  bool editing() const;
  std::size_t page_reads() const;
  std::size_t cached_cells() const;
  std::string_view status() const;

  LedgerSource data;
  cgpui::DataGrid grid;
  bool ready = false;
  double layout_ms = 0;

 private:
  enum class Action { edit, undo, redo };
  void completed(const cgpui::ViewContext& frame);
  void pump(const cgpui::ViewContext& cx);
  void submit(Action action, std::vector<cgpui::GridEdit> changes, const cgpui::ViewContext& cx);
  void begin();
  void dismiss(const cgpui::ViewContext& cx);
  void copy(const cgpui::ViewContext& cx);
  void paste(const cgpui::ViewContext& cx);
  void transfer(bool paste, const cgpui::ViewContext& cx);
  bool shortcut(const cgpui::KeyboardKey& key, const cgpui::ViewContext& cx);

  cgpui::WorkbenchTheme theme_;
  std::shared_ptr<cgpui::GridEditor> editor_;
  cgpui::GridValue before_;
  std::string status_;
  std::size_t reads_ = 0;
  std::size_t workers_ = 0;
  bool saving_ = false;
  enum class Transfer { idle, active, cancelled };
  Transfer transfer_ = Transfer::idle;
  bool retired_preedit_ = false;
  bool first_ = true;
  bool embedded_ = false;
  std::function<void()> redraw_;
  // Last member: detach completions before destroying the view's state.
  cgpui::TaskGroup tasks_;
};

} // namespace lab::grid
