#include "SampleStore.h"
using namespace vortex; using juce::String; using juce::var;

SampleStore::SampleStore() { formats.registerBasicFormats(); stagedSlices.reserve (kMaxSlices + 1); }
SampleStore::~SampleStore() { pool.removeAllJobs (true, 20000); delete incoming.exchange (nullptr); delete retired.exchange (nullptr); }
void SampleStore::fail (const String& e) { const juce::ScopedLock l (lock); error = e; changed = true; }
String SampleStore::takeError() { const juce::ScopedLock l (lock); return std::exchange (error, {}); }

void SampleStore::install (Entry e) {
    e.slices = cleanSlices (std::move (e.slices), e.data ? e.data->frames : 0); auto* ref = new SampleRef { e.data, e.slices };
    const juce::ScopedLock l (lock); entry = std::move (e); if (entry.data != nullptr) { if (entry.key == 0) entry.key = ++keys; std::erase_if (kept, [&] (const Entry& x) { return x.key == entry.key; }); kept.push_back (entry); std::int64_t size = 0; size_t first = kept.size(); while (first > 0 && kept.size() - first < 14 && (size += (std::int64_t) kept[first - 1].data->frames * kept[first - 1].data->channels) < 20'000'000) --first; kept.erase (kept.begin(), kept.begin() + (std::ptrdiff_t) std::min (first, kept.size() - 1)); }
    { const juce::SpinLock::ScopedLockType s (sliceLock); slicesReady = false; } delete incoming.exchange (ref); hasIncoming = true; delete retired.exchange (nullptr); changed = true;
}
void SampleStore::service (Engine& e) {                                      // never waits, never frees: what is no longer needed goes back through `retired`
    if (retired.load() == nullptr) if (const auto* old = e.takeRetired()) retired = old;
    if (hasIncoming && e.readyForSample()) { hasIncoming = false; if (const auto* s = incoming.exchange (nullptr)) e.setSample (s); }
    if (const juce::SpinLock::ScopedTryLockType l (sliceLock); l.isLocked() && slicesReady && e.readyForSample()) { e.setSlices (stagedSlices.data(), (int) stagedSlices.size()); slicesReady = false; }
}
void SampleStore::release (Engine& e) { delete e.takeRetired(); e.panic(); delete e.takeRetired(); e.setSample (nullptr); delete e.takeRetired(); }

// ---------------------------------------------------------------- import
void SampleStore::decode (std::unique_ptr<juce::InputStream> in, const String& name) {
    std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (std::move (in))); if (r == nullptr || r->lengthInSamples <= 0 || r->sampleRate <= 0) { fail ("This file is not audio that VORTEX can read: " + name); return; }
    const auto most = (juce::int64) (kMaxSeconds * r->sampleRate); const int n = (int) std::min (r->lengthInSamples, most), ch = std::min (2, (int) r->numChannels);
    juce::AudioBuffer<float> b (ch, n); b.clear(); if (! r->read (&b, 0, n, 0, true, ch > 1)) { fail ("This file could not be read to the end: " + name); return; }
    Entry e; e.name = name; e.cut = r->lengthInSamples > most; const float peak = b.getMagnitude (0, n); if (peak > 1) b.applyGain (1 / peak);
    e.data = SampleData::make (b.getReadPointer (0), ch > 1 ? b.getReadPointer (1) : nullptr, n, r->sampleRate); e.packed = pack (*e.data); e.slices = transientSlices (*e.data, .5f); install (std::move (e));
}
void SampleStore::loadFile (const juce::File& f) { pool.addJob ([this, f] { if (auto s = f.createInputStream()) decode (std::move (s), f.getFileName()); else fail ("Cannot open " + f.getFileName()); }); }
void SampleStore::loadMemory (juce::MemoryBlock m, const String& name) { pool.addJob ([this, name, data = std::make_shared<juce::MemoryBlock> (std::move (m))] { decode (std::make_unique<juce::MemoryInputStream> (*data, true), name); }); }
void SampleStore::loadDemo() { pool.addJob ([this] { Entry e; e.name = "Demo"; e.data = demoSample(); e.slices = gridSlices (e.data->frames, 8); e.packed = "demo"; install (std::move (e)); }); }
int SampleStore::loadTake (std::shared_ptr<const SampleData> d, std::vector<int> slices, const String& name) { Entry e; e.name = name; e.data = std::move (d); e.packed = pack (*e.data); e.slices = std::move (slices); { const juce::ScopedLock l (lock); e.key = ++keys; } const int key = e.key; install (std::move (e)); return key; }
bool SampleStore::goBack (int key) { Entry e; { const juce::ScopedLock l (lock); for (auto& x : kept) if (x.key == key) e = x; } if (e.data == nullptr) return false; install (std::move (e)); return true; }
void SampleStore::clear() { pool.addJob ([this] { install ({}); }); }

void SampleStore::setSlices (std::vector<int> v) {
    const juce::ScopedLock l (lock); if (entry.data == nullptr) return; entry.slices = cleanSlices (std::move (v), entry.data->frames); for (auto& x : kept) if (x.key == entry.key) x.slices = entry.slices;
    const juce::SpinLock::ScopedLockType s (sliceLock); stagedSlices.assign (entry.slices.begin(), entry.slices.end()); slicesReady = true;
}
void SampleStore::detect (float k) { std::shared_ptr<const SampleData> d; { const juce::ScopedLock l (lock); d = entry.data; } if (d == nullptr) return; setSlices (transientSlices (*d, k)); changed = true; }

// ---------------------------------------------------------------- for the interface
var SampleStore::overview (const SampleData& d, double from, double to, int columns) const { std::vector<float> p ((size_t) columns * 2); samplePeaks (d, from, to, columns, p.data()); std::vector<juce::int8> q; for (float x : p) q.push_back ((juce::int8) juce::roundToInt (juce::jlimit (-1.f, 1.f, x) * 127)); return juce::Base64::toBase64 (q.data(), q.size()); }
var SampleStore::describe() const {
    const juce::ScopedLock l (lock); auto* o = new juce::DynamicObject(); const var v (o); o->setProperty ("name", entry.name); o->setProperty ("key", entry.key); o->setProperty ("frames", entry.data ? entry.data->frames : 0); if (entry.data == nullptr) return v;
    o->setProperty ("rate", entry.data->rate); o->setProperty ("channels", entry.data->channels); o->setProperty ("cut", entry.cut); juce::Array<var> s; for (int x : entry.slices) s.add (x); o->setProperty ("slices", s); return v;
}
var SampleStore::peaks (double from, double to, int columns) const { std::shared_ptr<const SampleData> d; { const juce::ScopedLock l (lock); d = entry.data; } if (d == nullptr || ! (to > from) || ! std::isfinite (from) || ! std::isfinite (to)) return {}; return overview (*d, from, to, juce::jlimit (1, 4096, columns)); }

// ---------------------------------------------------------------- project: FLAC, 24 bits, as text
String SampleStore::pack (const SampleData& d) {
    juce::MemoryBlock m; { std::unique_ptr<juce::OutputStream> out = std::make_unique<juce::MemoryOutputStream> (m, false); const float* ch[2] { d.read (0), d.read (1) };
        const auto options = juce::AudioFormatWriterOptions{}.withSampleRate (d.rate).withNumChannels (d.channels).withBitsPerSample (24); juce::FlacAudioFormat flac; juce::WavAudioFormat wav;
        auto w = flac.createWriterFor (out, options); if (w == nullptr) w = wav.createWriterFor (out, options); if (w == nullptr || ! w->writeFromFloatArrays (ch, d.channels, d.frames)) return {}; }
    return juce::Base64::toBase64 (m.getData(), m.getSize());
}
var SampleStore::toVar() const {
    const juce::ScopedLock l (lock); if (entry.data == nullptr) return {}; auto* o = new juce::DynamicObject(); const var v (o); o->setProperty ("name", entry.name); o->setProperty ("rate", entry.data->rate); o->setProperty ("cut", entry.cut);
    juce::Array<var> s; for (int x : entry.slices) s.add (x); o->setProperty ("slices", s); o->setProperty ("audio", entry.packed); return v;
}
void SampleStore::fromVar (const var& v) {
    pool.removeAllJobs (true, 20000); Entry e; if (const auto text = v["audio"].toString(); text.isNotEmpty()) {
        e.name = v["name"].toString(); e.cut = v["cut"]; e.packed = text;
        if (text == "demo") e.data = demoSample();
        else { juce::MemoryOutputStream m; if (! juce::Base64::convertFromBase64 (m, text)) { fail ("The sample saved in this project is damaged"); return; } std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (std::make_unique<juce::MemoryInputStream> (m.getMemoryBlock(), true)));
            if (r == nullptr || r->lengthInSamples <= 0 || r->lengthInSamples > (juce::int64) (kMaxSeconds * 768000)) { fail ("The sample saved in this project is damaged"); return; } const int n = (int) r->lengthInSamples, ch = std::min (2, (int) r->numChannels); juce::AudioBuffer<float> b (ch, n); r->read (&b, 0, n, 0, true, ch > 1); e.data = SampleData::make (b.getReadPointer (0), ch > 1 ? b.getReadPointer (1) : nullptr, n, r->sampleRate); }
        if (const auto* a = v["slices"].getArray()) for (auto& x : *a) e.slices.push_back ((int) x);
    } else { const juce::ScopedLock l (lock); if (entry.data == nullptr) return; }
    install (std::move (e));
}
