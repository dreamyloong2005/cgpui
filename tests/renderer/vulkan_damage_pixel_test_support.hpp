#pragma once

#include "vulkan_loader_windows_internal.hpp"

#include <array>
#include <map>
#include <optional>
#include <span>
#include <vector>

namespace cgpui_test {

struct DamagePass {
  unsigned generation = 0;
  std::uint32_t image = 0;
  VkExtent2D extent{};
  VkRect2D area{};
  bool clipped = true;
};

// Serial forwarding observer. Install above the recovery fixture so simulated
// failures are visible too; restore its imports before it leaves scope.
class DamageTrace {
 public:
  DamageTrace();
  ~DamageTrace();
  DamageTrace(const DamageTrace&) = delete;
  DamageTrace& operator=(const DamageTrace&) = delete;
  [[nodiscard]] bool installed() const { return installed_; }
  void begin_frame();
  [[nodiscard]] std::optional<DamagePass> completed_pass(std::span<const VkExtent2D> blur_sizes = {}) const;

 private:
  bool installed_ = false;
};

inline constexpr unsigned damage_stage_frames = 40;
bool changes_inside(VkRect2D area, const cgpui::RendererFramePixels& before,
                    const cgpui::RendererFramePixels& after);
void paint_damage_scene(cgpui::RenderFrame& frame, unsigned step);

struct DamageStage {
  std::map<std::uint32_t, unsigned> previous;
  std::array<unsigned, 5> partials{};
  std::uint64_t updated = 0, total = 0;

  bool check(unsigned stage, unsigned step, bool enabled, DamagePass pass,
      cgpui::RendererFramePixels pixels, std::vector<cgpui::RendererFramePixels>& reference);
  bool finish(unsigned stage, bool enabled) const;
  bool uncaptured(cgpui::Renderer& renderer, DamageTrace& trace, unsigned stage,
                  std::vector<cgpui::RendererFramePixels>& reference);
};

} // namespace cgpui_test
