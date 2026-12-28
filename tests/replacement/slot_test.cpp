#include "slot.hpp"

#include <chrono>
#include <cstdint>
#include <iostream>
#include <semaphore>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <utility>

namespace {
using namespace replacement;
using namespace std::chrono_literals;

static_assert(std::is_move_constructible_v<Lease> && !std::is_move_assignable_v<Lease>);
static_assert(!std::is_copy_constructible_v<Lease> && !std::is_copy_assignable_v<Lease>);

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

std::int32_t coarse(std::int32_t value) noexcept { return value + 10; }
std::int32_t fine(std::int32_t value) noexcept { return value + 1; }
const Logic original{progress_abi, 2, coarse}, candidate{progress_abi, 3, fine};

bool rejects_initial(Logic logic) {
  try {
    Slot slot(logic);
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

bool validation() {
  Slot slot(original);
  for (const Logic bad : {Logic{progress_abi + 1, 3, fine}, Logic{progress_abi, 3, nullptr},
                          Logic{progress_abi, 0, fine}}) {
    CHECK(rejects_initial(bad));
    CHECK(slot.replace(bad) == Result::incompatible);
    CHECK(slot.revision() == 2 && slot.acquire().next(25) == 35);
  }
  CHECK(slot.replace({progress_abi, 2, fine}) == Result::stale);
  CHECK(slot.replace({progress_abi, 1, fine}) == Result::stale);
  CHECK(slot.revision() == 2 && slot.acquire().next(25) == 35);
  CHECK(slot.replace(candidate) == Result::installed);
  CHECK(slot.replace(original) == Result::stale);
  CHECK(slot.revision() == 3 && slot.acquire().next(25) == 26);
  return true;
}

bool image_lifetime() {
  std::weak_ptr<const void> image;
  {
    auto lease = [&] {
      auto logic = candidate;
      logic.image = std::make_shared<int>(1);
      image = logic.image;
      Slot slot(std::move(logic));
      return slot.acquire();
    }();
    CHECK(!image.expired() && lease.next(42) == 43);
  }
  CHECK(image.expired());
  auto logic = original;
  logic.image = std::make_shared<int>(2);
  image = logic.image;
  Slot slot(std::move(logic));
  CHECK(!image.expired() && slot.replace(candidate) == Result::installed && image.expired());
  return true;
}

bool queued_callback() {
  Slot slot(original);
  {
    // The moved-from task is destroyed before the callback ever runs.
    auto callback = [&] {
      auto task = slot.acquire();
      return [pin = std::move(task)](std::int32_t percent) { return pin.next(percent); };
    }();
    CHECK(slot.replace(candidate) == Result::busy);
    {
      auto second = slot.acquire();
      CHECK(slot.replace(candidate) == Result::busy);
      CHECK(second.next(25) == 35);
    }
    CHECK(slot.replace(candidate) == Result::busy);
    CHECK(callback(25) == 35);
    CHECK(slot.replace(candidate) == Result::busy); // invocable again until destruction
    CHECK(slot.revision() == 2 && callback(35) == 45);
  }
  CHECK(slot.replace(candidate) == Result::installed);
  CHECK(slot.revision() == 3 && slot.acquire().next(45) == 46);
  return true;
}

// One-shot latches inside the registered function, not around acquire().
// Deadlines only fail a stalled test; ordering never depends on a sleep.
std::binary_semaphore entered{0}, resume_call{0};
std::int32_t blocked(std::int32_t value) noexcept {
  entered.release();
  return resume_call.try_acquire_for(10s) ? coarse(value) : -1;
}

bool in_flight() {
  Slot slot({progress_abi, 2, blocked});
  std::int32_t output = -1;
  std::jthread worker([&] { output = slot.acquire().next(25); });
  const bool running = entered.try_acquire_for(5s);
  const auto result = slot.replace(candidate);
  const auto during = slot.revision();
  resume_call.release();
  worker.join();
  CHECK(running && result == Result::busy && during == 2 && output == 35);
  CHECK(slot.replace(candidate) == Result::installed);
  CHECK(slot.replace(original) == Result::stale);
  CHECK(slot.revision() == 3 && slot.acquire().next(output) == 36);
  return true;
}
} // namespace

int main() {
  return validation() && image_lifetime() && queued_callback() && in_flight() ? 0 : 1;
}
