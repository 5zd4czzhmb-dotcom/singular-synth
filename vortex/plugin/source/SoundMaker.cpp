#include "SoundMaker.h"
using namespace vortex;

Patch SoundMaker::make (Creator& c, const juce::var& m, const Patch& now, const SampleRef& s) {
    Locks locks; locks.areas = (unsigned) (int) m["areas"]; if (const auto* a = m["knobs"].getArray()) for (auto& x : *a) if (const int i = x; i >= 0 && i < P_COUNT) locks.params.set ((size_t) i);
    const auto number = [&] (const char* key, float lo, float hi) { const auto x = (float) (double) m[key]; return std::isfinite (x) ? juce::jlimit (lo, hi, x) : lo; }; const auto seed = (std::uint32_t) (juce::int64) m["seed"]; const auto* sample = s.data ? &s : nullptr;
    if (m["what"].toString() == "generate") return c.generate (now, m["kind"], seed, locks, sample);
    return c.mutate (now, { number ("amount", 0, 1), m["character"], number ("speed", -1, 1), number ("complexity", 0, 1), number ("density", 0, 1) }, seed, locks, m["bass"], sample);
}
juce::var SoundMaker::pack (const Patch& p) { std::vector<float> flat ((size_t) Patch::kFloats); p.write (flat.data()); juce::Array<juce::var> a; a.ensureStorageAllocated (Patch::kFloats); for (float x : flat) a.add ((double) x); return a; }
void SoundMaker::start (const juce::var& request, const Patch& now, SampleRef sample, std::function<void (juce::var)> done) {
    if (pool.getNumJobs() > 0) return;
    pool.addJob ([this, request, now, sample = std::move (sample), done = std::move (done), still = std::weak_ptr<bool> (alive)] { const auto made = std::make_shared<Patch> (make (creator, request, now, sample)); juce::MessageManager::callAsync ([made, done, still] { if (still.lock()) done (pack (*made)); }); });
}
