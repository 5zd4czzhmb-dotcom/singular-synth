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
juce::var SoundMaker::notes (const Phrase& p) { juce::Array<juce::var> all; for (const auto& n : p.notes) all.add (juce::Array<juce::var> { (int) n.at, (int) n.length, (int) n.key, (int) n.velocity }); return all; }
void SoundMaker::record (Take t, SampleStore& store, std::function<void (juce::var)> done) {
    if (pool.getNumJobs() > 0) { done ({}); return; }
    pool.addJob ([this, t = std::move (t), &store, done = std::move (done), still = std::weak_ptr<bool> (alive)] {
        const auto r = vortex::record (t.patch, t.second ? &*t.second : nullptr, t.sample.data ? &t.sample : nullptr, t.phrase, t.bpm, t.rate); const int bars = std::min (kRecordBars, t.phrase.bars), frames = (int) r.left.size(); constexpr int root = 36;
        const int key = store.loadTake (SampleData::make (r.left.data(), r.right.data(), frames, r.rate), gridSlices (frames, bars * 16), t.name); const auto made = std::make_shared<Patch> (replay (t.patch, r.gain, root)); const auto order = std::make_shared<Phrase> (inOrder (bars, root));
        juce::MessageManager::callAsync ([made, order, key, bars, done, still] { if (! still.lock()) return; auto* o = new juce::DynamicObject(); const juce::var v (o); o->setProperty ("t", "resampled"); o->setProperty ("patch", pack (*made)); o->setProperty ("bars", bars); o->setProperty ("notes", notes (*order)); o->setProperty ("key", key); done (v); });
    });
}
