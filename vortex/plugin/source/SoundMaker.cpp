#include "SoundMaker.h"
using namespace vortex;

Patch SoundMaker::make (Creator& c, const juce::var& m, const Patch& now, const SampleRef& s, const BassMap* bass) {
    Locks locks; locks.areas = (unsigned) (int) m["areas"]; if (const auto* a = m["knobs"].getArray()) for (auto& x : *a) if (const int i = x; i >= 0 && i < P_COUNT) locks.params.set ((size_t) i);
    const auto number = [&] (const char* key, float lo, float hi) { const auto x = (float) (double) m[key]; return std::isfinite (x) ? juce::jlimit (lo, hi, x) : lo; }; const auto seed = (std::uint32_t) (juce::int64) m["seed"]; const auto* sample = s.data ? &s : nullptr;
    if (m["what"].toString() == "generate") return c.generate (now, m["kind"], seed, locks, sample, bass);
    return c.mutate (now, { number ("amount", 0, 1), m["character"], number ("speed", -1, 1), number ("complexity", 0, 1), number ("density", 0, 1) }, seed, locks, m["bass"], sample);
}
juce::var SoundMaker::pack (const Patch& p) { std::vector<float> flat ((size_t) Patch::kFloats); p.write (flat.data()); juce::Array<juce::var> a; a.ensureStorageAllocated (Patch::kFloats); for (float x : flat) a.add ((double) x); return a; }
void SoundMaker::start (const juce::var& request, const Patch& now, SampleRef sample, std::function<void (juce::var)> done, BassMap bass) {
    if (pool.getNumJobs() > 0) return;
    pool.addJob ([this, bass = std::move (bass), request, now, sample = std::move (sample), done = std::move (done), still = std::weak_ptr<bool> (alive)] { const auto made = std::make_shared<Patch> (make (creator, request, now, sample, bass.known() ? &bass : nullptr)); juce::MessageManager::callAsync ([made, done, still] { if (still.lock()) done (pack (*made)); }); });
}
static std::function<void()> tell (std::function<void (juce::String)> done, const BassMap& m, std::weak_ptr<bool> still) { return [done = std::move (done), text = m.known() ? juce::String (m.write()) : juce::String(), still = std::move (still)] { if (still.lock()) done (text); }; }
void SoundMaker::hear (const juce::File& file, double bpm, std::function<void (juce::String)> done) {
    pool.addJob ([file, bpm, done = std::move (done), still = std::weak_ptr<bool> (alive)] {
        juce::AudioFormatManager formats; formats.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (file)); BassMap m;
        if (r != nullptr && r->lengthInSamples > 0 && r->sampleRate > 0) {                                // read piece by piece, in mono, at a fraction of the rate: only the low end matters
            const int by = std::max (1, (int) (r->sampleRate / 11000)), channels = std::min (2, (int) r->numChannels), piece = by * 16384; const auto most = std::min (r->lengthInSamples, (juce::int64) (r->sampleRate * 1500)); std::vector<float> mono; mono.reserve ((size_t) (most / by) + 1); juce::AudioBuffer<float> b (channels, piece);
            for (juce::int64 at = 0; at < most; at += piece) { const int n = (int) std::min ((juce::int64) piece, most - at); b.clear(); if (! r->read (&b, 0, n, at, true, channels > 1)) break; for (int i = 0; i + by <= n; i += by) { float s = 0; for (int c = 0; c < channels; ++c) for (int k = 0; k < by; ++k) s += b.getSample (c, i + k); mono.push_back (s / (float) (by * channels)); } }
            m = hearBass (mono.data(), (int) mono.size(), r->sampleRate / by, bpm);
        }
        juce::MessageManager::callAsync (tell (done, m, still));
    });
}
void SoundMaker::hear (juce::MemoryBlock data, double rate, double bpm, std::function<void (juce::String)> done) {
    pool.addJob ([data = std::make_shared<juce::MemoryBlock> (std::move (data)), rate, bpm, done = std::move (done), still = std::weak_ptr<bool> (alive)] { const int n = (int) (data->getSize() / 2); std::vector<float> x ((size_t) n); const auto* p = static_cast<const char*> (data->getData()); for (int i = 0; i < n; ++i) x[(size_t) i] = (float) (std::int16_t) juce::ByteOrder::littleEndianShort (p + 2 * i) / 32768.f; juce::MessageManager::callAsync (tell (done, rate >= 8000 && rate <= 48000 ? hearBass (x.data(), n, rate, bpm) : BassMap(), still)); });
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
