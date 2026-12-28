#pragma once

#include "../external_image/probe.hpp"

namespace lab::external::metal {

// The shared scenario owns the Dock and reference pixels. Keep the Cocoa
// per-frame pool, Metal accounting and asynchronous retirement local here.
struct Probe {
  Scenario scene;
  bool show(const cgpui::NativePass::Handle& pass, unsigned number,
            bool visible = true, bool expand = false, bool capture = true);
  bool reject(const cgpui::NativePass::Handle& pass, std::string_view reason,
              const cgpui::NativePass::Handle& extra = {});
};

bool drained(const Counts& counts);
bool publications(Probe& probe, cgpui::Renderer& other, const std::shared_ptr<Counts>& counts,
                  cgpui::NativePass::Handle& last);
bool independent_queue(Probe& probe, const std::shared_ptr<Counts>& counts, cgpui::NativePass::Handle& last);

} // namespace lab::external::metal
