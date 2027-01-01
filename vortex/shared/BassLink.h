#pragma once
// How a bass tells VORTEX what it plays, without any cable in the host: a small text file in a folder both know.
// Header only, needs juce_core and juce_events. A bass plugin owns a Writer; VORTEX uses read().
// The file, one value a line:   VORTEX-BASS 1 / pid=.. / id=.. / name=.. / time=.. (ms, renewed every 3 s) / loop=MAP / song=MAP
// MAP is  1|tempo x 100|root 0-11 (0 is C)|scale or -1|one character a sixteenth, 16 a bar:  '.' no bass, '?' not heard yet, A-Z then a-z: MIDI keys 24 to 75.
// `song` starts at the first bar of the host's song and holds what was really played there; `loop` is the pattern that would play, known even before the song has run.
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <array>
#include <atomic>
#include <cmath>
#include <algorithm>
#include <vector>
#if JUCE_WINDOWS
 #include <process.h>
#else
 #include <unistd.h>
#endif

namespace basslink {
constexpr int kBars = 1024; constexpr signed char None = -1, Unknown = -2;
inline juce::File folder() {
    const auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    return base.getChildFile ("Application Support/Vortex Audio/Bass link");
   #else
    return base.getChildFile ("Vortex Audio/Bass link");
   #endif
}
inline juce::String pid() {
   #if JUCE_WINDOWS
    return juce::String ((juce::int64) ::_getpid());
   #else
    return juce::String ((juce::int64) ::getpid());
   #endif
}

/** Lives in the processor of the bass. Audio thread: block(), then on() and off() for each bass note of the block, in order. Message thread: everything else. */
class Writer final : private juce::Timer {
public:
    explicit Writer (const juce::String& pluginName, juce::File where = folder()) : name (pluginName), place (std::move (where)) { for (auto& s : steps) s.store (Unknown, std::memory_order_relaxed); startTimer (1000); }
    ~Writer() override { stopTimer(); if (written) file().deleteFile(); }

    /** At the start of each block: the host's position at its first sample. */
    void block (double quarters, double bpm, double rate, int samples, bool rolling) {
        if (! (bpm > 1) || ! (rate > 0) || samples <= 0) { running = false; return; } tempo.store ((int) std::lround (bpm * 100), std::memory_order_relaxed); running = rolling && std::isfinite (quarters); start = quarters; each = bpm / 60 / rate; if (! running) return;
        for (long long i = (long long) std::ceil (quarters * 4 - 1e-6), end = (long long) std::ceil ((quarters + samples * each) * 4 - 1e-6); i < end; ++i) put (i, sounding);          // each sixteenth that begins here: silent, unless a note holds over it
    }
    void on (int key, int sample) { sounding = (signed char) juce::jlimit (24, 75, key); if (running) put (at (sample), sounding); }
    void off (int sample) { if (running && sounding >= 0) { const double q = (start + sample * each) * 4; const auto i = (long long) std::floor (q + 1e-6); if (q - (double) i < .2 && q - (double) i > -1e-3) put (i, None, sounding); } sounding = None; }      // a note that only spills over the line does not count for the next sixteenth

    /** The pattern that would play: 16 values a bar, a MIDI key or -1. Empty: not known. */
    void setLoop (std::vector<int> keys) { loop = std::move (keys); loop.resize (std::min ((size_t) kBars * 16, loop.size() / 16 * 16)); changed.store (true); }
    void write() {
        const auto now = juce::Time::currentTimeMillis(); if (! changed.exchange (false) && now - last < 3000) return; last = now; int end = 0; for (int i = 0; i < kBars * 16; ++i) if (steps[(size_t) i].load (std::memory_order_relaxed) != Unknown) end = i + 1; end = (end + 15) / 16 * 16;
        juce::String t; t << "VORTEX-BASS 1\npid=" << pid() << "\nid=" << id << "\nname=" << name << "\ntime=" << juce::String (now) << "\nloop=" << map ((int) loop.size(), [&] (int i) { return loop[(size_t) i]; }) << "\nsong=" << map (end, [&] (int i) { return (int) steps[(size_t) i].load (std::memory_order_relaxed); }) << "\n";
        if (place.createDirectory().wasOk()) written = file().replaceWithText (t, false, false, "\n") || written;
    }
private:
    void timerCallback() override { write(); }
    juce::File file() const { return place.getChildFile (id + ".txt"); }
    long long at (int sample) const { return (long long) std::floor ((start + sample * each) * 4 + .12); }                 // a hair early still belongs to the sixteenth it aims at
    void put (long long i, signed char v, signed char only = Unknown) { if (i < 0 || i >= kBars * 16) return; auto& s = steps[(size_t) i]; const auto was = s.load (std::memory_order_relaxed); if (was == v || (only != Unknown && was != only)) return; s.store (v, std::memory_order_relaxed); changed.store (true, std::memory_order_relaxed); }
    template <typename F> juce::String map (int n, F&& key) const { if (n == 0) return {}; std::array<int, 12> count {}; juce::String s; s.preallocateBytes ((size_t) n + 32); juce::MemoryOutputStream o; for (int i = 0; i < n; ++i) { int k = key (i); if (k == Unknown) o << '?'; else if (k < 0) o << '.'; else { k = juce::jlimit (24, 75, k); ++count[(size_t) (k % 12)]; o << (char) (k < 50 ? 'A' + k - 24 : 'a' + k - 50); } } return "1|" + juce::String (tempo.load()) + "|" + juce::String ((int) (std::max_element (count.begin(), count.end()) - count.begin())) + "|-1|" + o.toString(); }

    juce::String name, id { juce::Uuid().toString() }; juce::File place; std::array<std::atomic<signed char>, (size_t) kBars * 16> steps; std::atomic<int> tempo { 19000 }; std::atomic<bool> changed { false }; std::vector<int> loop; juce::int64 last = 0; bool written = false;
    double start = 0, each = 0; bool running = false; signed char sounding = None;                                         // audio thread
};

struct Entry { juce::String name, loop, song; bool sameHost = false; juce::int64 time = 0; };
/** The basses that are open now, those of this host first. */
inline std::vector<Entry> read (const juce::File& where = folder()) {
    std::vector<Entry> all; if (! where.isDirectory()) return all; const auto now = juce::Time::currentTimeMillis();
    for (const auto& f : where.findChildFiles (juce::File::findFiles, false, "*.txt")) { if (f.getSize() > 200000) continue; auto lines = juce::StringArray::fromLines (f.loadFileAsString()); if (lines[0] != "VORTEX-BASS 1") continue; Entry e; for (const auto& l : lines) { const auto key = l.upToFirstOccurrenceOf ("=", false, false), v = l.fromFirstOccurrenceOf ("=", false, false); if (key == "name") e.name = v.substring (0, 60); else if (key == "loop") e.loop = v; else if (key == "song") e.song = v; else if (key == "time") e.time = v.getLargeIntValue(); else if (key == "pid") e.sameHost = v == pid(); }
        if (std::abs (now - e.time) < 10000) all.push_back (std::move (e)); else if (now - e.time > 86400000) f.deleteFile(); }
    std::stable_sort (all.begin(), all.end(), [] (const Entry& a, const Entry& b) { return a.sameHost && ! b.sameHost; }); return all;
}
}
