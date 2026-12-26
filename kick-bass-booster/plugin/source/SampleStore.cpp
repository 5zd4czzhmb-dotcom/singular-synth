#include "SampleStore.h"
using namespace kbb; using juce::String; using juce::var;

SampleStore::SampleStore (Engine& e) : engine (e) { formats.registerBasicFormats(); }
SampleStore::~SampleStore() { pool.removeAllJobs (true, 20000); }
void SampleStore::fail (const String& e) { const juce::ScopedLock l (lock); error = e; }
String SampleStore::takeError() { const juce::ScopedLock l (lock); return std::exchange (error, {}); }
void SampleStore::install (int slot, Entry e) { const juce::ScopedLock l (lock); engine.setSample ((Engine::Slot) slot, e.data); entries[slot] = std::move (e); }

SamplePtr SampleStore::read (std::unique_ptr<juce::InputStream> in) {
    std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (std::move (in))); if (r == nullptr || r->lengthInSamples <= 0 || r->sampleRate <= 0 || r->sampleRate > 768000) return {};
    const int n = (int) std::min<double> ((double) r->lengthInSamples, Sample::kMaxSeconds * r->sampleRate), ch = juce::jlimit (1, 2, (int) r->numChannels); juce::AudioBuffer<float> b (ch, n); b.clear();
    return r->read (&b, 0, n, 0, true, ch > 1) ? Sample::make (b.getArrayOfReadPointers(), ch, n, r->sampleRate) : nullptr;
}
void SampleStore::decode (int slot, std::unique_ptr<juce::InputStream> in, const String& name) {
    Entry e; e.data = read (std::move (in)); if (e.data == nullptr) { fail ("No sound could be read from " + name); return; }
    e.name = name; e.key = juce::jlimit (12, 83, detectNote (*e.data, 36)); e.packed = pack (*e.data); install (slot, std::move (e)); imported.fetch_or (1 << slot);
}
void SampleStore::loadFile (int slot, const juce::File& f) { pool.addJob ([this, slot, f] { if (auto s = f.createInputStream()) decode (slot, std::move (s), f.getFileName()); else fail ("Cannot open " + f.getFileName()); }); }
void SampleStore::loadMemory (int slot, juce::MemoryBlock m, const String& name) { pool.addJob ([this, slot, name, data = std::make_shared<juce::MemoryBlock> (std::move (m))] { decode (slot, std::make_unique<juce::MemoryInputStream> (*data, true), name); }); }
void SampleStore::clear (int slot) { pool.addJob ([this, slot] { install (slot, {}); }); }

var SampleStore::describe (int slot) const {
    const juce::ScopedLock l (lock); const auto& e = entries[slot]; if (e.data == nullptr) return {}; auto* o = new juce::DynamicObject(); const var v (o);
    o->setProperty ("name", e.name); o->setProperty ("seconds", (double) e.data->data.size() / e.data->rate); o->setProperty ("key", e.key); return v;
}
String SampleStore::pack (const Sample& s) {
    juce::MemoryBlock m; { std::unique_ptr<juce::OutputStream> out = std::make_unique<juce::MemoryOutputStream> (m, false); const float* ch[1] { s.data.data() };
        const auto options = juce::AudioFormatWriterOptions{}.withSampleRate (s.rate).withNumChannels (1).withBitsPerSample (24); juce::FlacAudioFormat flac; juce::WavAudioFormat wav;
        auto w = flac.createWriterFor (out, options); if (w == nullptr) w = wav.createWriterFor (out, options); if (w == nullptr || ! w->writeFromFloatArrays (ch, 1, (int) s.data.size())) return {}; }
    return juce::Base64::toBase64 (m.getData(), m.getSize());
}
var SampleStore::toVar() const {
    const juce::ScopedLock l (lock); juce::Array<var> all;
    for (const auto& e : entries) { auto* o = new juce::DynamicObject(); const var v (o); if (e.data) { o->setProperty ("name", e.name); o->setProperty ("key", e.key); o->setProperty ("audio", e.packed); } all.add (v); }
    return all;
}
void SampleStore::fromVar (const var& v) {
    pool.removeAllJobs (true, 20000); imported = 0; for (int k = 0; k < 2; ++k) put (k, v.isArray() ? v[k] : var());
}
void SampleStore::put (int k, const var& x) {
    Entry e;
    if (const auto text = x["audio"].toString(); text.isNotEmpty()) { juce::MemoryOutputStream m; if (juce::Base64::convertFromBase64 (m, text)) e.data = read (std::make_unique<juce::MemoryInputStream> (m.getMemoryBlock(), true)); if (e.data == nullptr) fail ("The sample saved in this project is damaged"); else { e.name = x["name"].toString(); e.key = juce::jlimit (12, 83, (int) x["key"]); e.packed = text; } }
    install (k, std::move (e));
}
void SampleStore::audition (int slot, const var& x) {
    juce::MemoryOutputStream m; const auto text = x["audio"].toString(); if (text.isEmpty() || ! juce::Base64::convertFromBase64 (m, text)) return;
    if (auto s = read (std::make_unique<juce::MemoryInputStream> (m.getMemoryBlock(), true))) engine.setSample ((Engine::Slot) slot, std::move (s));
}
void SampleStore::endAudition() { const juce::ScopedLock l (lock); for (int k = 0; k < 2; ++k) engine.setSample ((Engine::Slot) k, entries[k].data); }
