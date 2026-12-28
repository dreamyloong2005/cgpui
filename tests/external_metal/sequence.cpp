#include "probe.hpp"

#include <iostream>
#include <thread>

namespace lab::external::metal {
namespace {
using namespace cgpui;
constexpr auto backend = RendererBackend::metal;
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << "Metal " << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool rejected_pair(Probe& probe, const std::shared_ptr<Source>& first, const NativePass::Handle& pass, bool hot) {
  // The second candidate fails after the first has staged a new cache entry.
  // Neither may be recorded. A hot cache must still own the first publication.
  const auto original = first->saved;
  const auto signal = first->completion;
  auto bad = std::make_shared<Source>();
  first->save_next = bad->save_next = true;
  first->publish(32, 24, 39);
  bad->publish(32, 24, 12, Fault::format);
  const auto extra = stream(backend, bad);
  CHECK(pass && extra && probe.reject(pass, hot ? "hot-cache" : "cold-cache", extra));
  for (const auto& source : {first, bad}) {
    const auto& counts = *source->counts;
    const auto previous = hot && source == first ? 1u : 0u;
    CHECK(!source->save_next && source->saved.expired() && counts.created == previous + 1 &&
          counts.recorded == previous && counts.retired == 1 && !counts.errors);
  }
  if (hot) {
    CHECK(!original.expired() && signal && !signal->load());
    first->saved = original;
    first->completion = signal;
  }
  return true;
}

bool delayed(Probe& probe, Renderer& other, const std::shared_ptr<Source>& source, const NativePass::Handle& pass) {
  const auto& counts = *source->counts;
  CHECK(probe.show(pass, 0) && !counts.created && counts.polls == 1);
  source->save_next = true;
  source->publish(32, 24, 37);
  CHECK(probe.show(pass, 37) && counts.created == 1 && counts.recorded == 1 && !counts.retired);
  Probe second{{other}};
  CHECK(second.reject(pass, "foreign") && counts.polls == 2);
  CHECK(rejected_pair(probe, source, pass, true));
  source->reuse = true;
  const auto duplicate = stream(backend, source);
  CHECK(duplicate && probe.reject(pass, "alias", duplicate) && counts.polls == 5);
  // Readback has confirmed the GPU write. Withhold the CPU publication for
  // three UI frames, then hand it to a different pass without another upload.
  for (int i = 0; i < 3; ++i) CHECK(probe.show(pass, 0));
  CHECK(!source->completion->load() && !source->saved.expired());
  std::thread publish([signal = source->completion] { signal->store(true, std::memory_order_release); });
  publish.join();
  CHECK(probe.show(pass, 37, true, true));
  {
    const auto held = source->saved.lock();
    CHECK(held && probe.show(duplicate, 37));
  }
  CHECK(counts.created == 2 && counts.recorded == 1 && counts.retired == 1 && counts.polls == 10);
  std::cout << "external.signal delayed=3 imports=1 uploads=1\n";
  CHECK(probe.show(pass, 0, false, true) && counts.polls == 10 && source->saved.expired() && drained(counts));
  source->reuse = false;
  source->publish(32, 24, 58);
  CHECK(probe.show(pass, 58) && counts.recorded == 2);
  return true;
}

bool invalid(Probe& probe, Source& source, const NativePass::Handle& pass) {
  const auto& counts = *source.counts;
  auto attempt = [&](Fault fault, const char* name) {
    const auto before = counts.created.load();
    source.publish(32, 24, 60, fault);
    return probe.reject(pass, name) && counts.created == before + 1 &&
           counts.recorded == 2 && counts.retired == before && !counts.errors;
  };
  CHECK(attempt(Fault::size, "extent") && attempt(Fault::format, "format"));
  CHECK(attempt(Fault::sync, "sync") && attempt(Fault::lease, "lease"));
  source.hide();
  CHECK(probe.show(pass, 0) && counts.created == 7 && drained(counts));
  return true;
}
} // namespace

bool publications(Probe& probe, Renderer& other, const std::shared_ptr<Counts>& counts, NativePass::Handle& last) {
  const auto cold = std::make_shared<Source>();
  // Exercise a local provider in the second renderer before it rejects
  // the first renderer's pass. Adapter names alone are not GPU identities.
  Probe second{{other}};
  CHECK(rejected_pair(second, cold, stream(backend, cold), false));
  auto source = std::make_shared<Source>();
  source->counts = counts;
  const auto pass = stream(backend, source);
  CHECK(pass && delayed(probe, other, source, pass) && invalid(probe, *source, pass));
  CHECK(counts->registry_id && counts->registry_id == cold->counts->registry_id);
  std::cout << "external.registry first=" << counts->registry_id
            << " second=" << cold->counts->registry_id << '\n';
  const auto wide = stream(backend, source, 48);
  source->publish(48, 24, 66);
  CHECK(wide && probe.show(wide, 66, true, true));
  CHECK(counts->created == 8 && counts->recorded == 3 && counts->retired == 7);
  // The last submitted image must stay live. Earlier in-flight images may
  // still be held by Metal completion handlers; do not require exactly one.
  for (unsigned i = 1; i <= 12; ++i) {
    source->publish(48, 24, 66 + i);
    CHECK(probe.show(wide, 66 + i, true, true, false));
    CHECK(counts->created == 8 + i && counts->recorded == 3 + i && counts->retired < counts->created);
  }
  std::cout << "external.uncaptured frames=12\n";
  source->publish(48, 24, 90);
  CHECK(probe.show(wide, 90));
  source->close();
  CHECK(probe.show(wide, 0) && drained(*counts));

  auto exiting = std::make_shared<Source>();
  exiting->counts = counts;
  exiting->save_next = true;
  exiting->publish(32, 24, 127);
  const auto orphan = stream(backend, exiting);
  CHECK(orphan && probe.show(orphan, 127, true, false, false));
  const auto weak = exiting->saved;
  exiting.reset();
  CHECK(!weak.expired() && counts->created == counts->retired + 1);
  CHECK(probe.show(orphan, 0) && weak.expired() && drained(*counts));
  std::cout << "external.exit live=0\n";
  auto tail = std::make_shared<Source>();
  tail->counts = counts;
  tail->publish(32, 24, 155);
  last = stream(backend, tail);
  CHECK(last && probe.show(last, 155, true, false, false));
  return !counts->errors && counts->created == 23 && counts->recorded == 18 && counts->retired == 22;
}
#undef CHECK
} // namespace lab::external::metal
