#include "ledger_scene.hpp"

#include "cgpui/ui/runtime_context.hpp"

#include <utility>

namespace lab::grid {
using namespace cgpui;

LedgerScene::~LedgerScene() {
  // No handles escape. Detach queued reads and writes before their captured
  // scene disappears; workers own their file, request or edit store.
  (void)tasks_.retire();
}

bool LedgerScene::settled() const { return !workers_ && !saving_ && !data.pages.pending(); }
bool LedgerScene::editing() const { return editor_ != nullptr; }
std::size_t LedgerScene::page_reads() const { return reads_; }
std::size_t LedgerScene::cached_cells() const { return data.pages.cached_cells(); }

void LedgerScene::bind(const ViewContext& main, std::function<void()> redraw) {
  // Keep completions alive when the panel moves or a floating window closes.
  if (embedded_ || !first_) return;
  tasks_ = main.create_task_group();
  redraw_ = std::move(redraw);
  embedded_ = true;
}

void LedgerScene::completed(const ViewContext& frame) {
  (void)tasks_.forget_completed_tasks();
  if (redraw_) redraw_();
  else frame.request_render();
}

void LedgerScene::pump(const ViewContext& cx) {
  while (workers_ < 2) {
    auto work = data.pages.take();
    if (!work) return;
    auto batch = std::make_shared<GridBatch>(work->query.version, std::vector<std::string>{});
    const auto task = tasks_.try_spawn_background_task(
        [file = data.file, work, batch](TaskCancellationToken stop) {
          if (!stop.cancellation_requested())
            batch->cells = file->read(work->rows, work->columns, work->stop);
        },
        [this, ticket = work->ticket, batch](const ViewContext& frame) {
          --workers_;
          if (data.pages.complete(ticket, std::move(*batch))) grid.invalidate_visible();
          // A stale worker may have been occupying the last slot.
          completed(frame);
        });
    if (task) {
      ++workers_;
      reads_ += work->rows.size() * work->columns.size();
    } else {
      data.pages.complete(work->ticket, std::move(*batch));
      grid.invalidate_visible();
      cx.request_render();
    }
  }
}

void LedgerScene::submit(Action action, std::vector<GridEdit> changes, const ViewContext& cx) {
  if (saving_) return;
  struct Outcome {
    GridCommit result = GridCommit::rejected;
    std::vector<GridKey> keys;
  };
  auto outcome = std::make_shared<Outcome>();
  const auto task = tasks_.try_spawn_background_task(
      [store = data.edits, action, changes = std::move(changes), outcome](TaskCancellationToken stop) {
        if (stop.cancellation_requested()) return;
        switch (action) {
          case Action::undo: outcome->result = store->undo(outcome->keys); break;
          case Action::redo: outcome->result = store->redo(outcome->keys); break;
          case Action::edit:
            outcome->result = store->commit(changes, outcome->keys);
            if (outcome->result == GridCommit::conflict)
              for (const auto& change : changes) outcome->keys.push_back(change.key);
            break;
        }
      },
      [this, outcome, action](const ViewContext& frame) {
        saving_ = false;
        // A sort, projection or scroll may have happened in the meantime.
        // Never apply by display position, and never fetch an off-screen page.
        for (auto key : outcome->keys) {
          if (auto value = data.loaded(key)) grid.patch(key, std::move(value->text));
        }
        if (outcome->result == GridCommit::conflict) status_ = "Conflict: refreshed; edit again";
        else if (outcome->result == GridCommit::rejected) status_ = "No changes applied";
        else if (action == Action::undo) status_ = "Undone";
        else if (action == Action::redo) status_ = "Redone";
        else status_ = "Applied to session";
        completed(frame);
      });
  saving_ = task.has_value();
  if (!saving_) status_ = "Could not start edit";
  cx.request_render();
}

} // namespace lab::grid
