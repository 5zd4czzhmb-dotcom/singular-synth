#pragma once
#include "kbb/Smart.h"
#include "Listen.h"

namespace kbb::ears {

struct Heard { Take kick, bass, both; };
/** Renders the pieces of a loop, and only again what a change can be heard in. */
struct Ear {
    Loop loop; double bpm; SamplePtr ks, bs; Values v; std::vector<Heard> heard;
    Ear (PatternPtr p, const Values& x, double tempo, SamplePtr k, SamplePtr b) : loop (std::move (p), x[G_GROOVE] < 1 ? 2 : (int) x[G_GROOVE], x[B_FLFO] > 0 && x[B_FSYNC] < 2), bpm (tempo), ks (std::move (k)), bs (std::move (b)), v (x) { for (const auto& piece : loop.pieces) heard.push_back ({ loop.play (piece, v, bpm, kickOnly, ks, bs), loop.play (piece, v, bpm, bassOnly, ks, bs), {} }); mix(); }
    static bool master (const Values& x) { return x[M_LOW] != 0 || x[M_MID] != 0 || x[M_HIGH] != 0 || x[M_TRANS] != 0 || x[M_SAT] > 0 || x[M_CLIP] > 0; }
    void mix() {
        for (size_t i = 0; i < heard.size(); ++i) { auto& h = heard[i]; if (master (v)) { h.both = loop.play (loop.pieces[i], v, bpm, whole, ks, bs); continue; } h.both = h.kick; const float up = dbToGain (v[M_LEVEL]); for (size_t k = 0; k < h.both.mid.size(); ++k) { h.both.mid[k] = up * (h.kick.mid[k] + h.bass.mid[k]); h.both.side[k] = up * (h.kick.side[k] + h.bass.side[k]); } }
    }
    Ear with (const Values& x) const {
        Ear e = *this; e.v = x; bool k = false, b = false, both = false;
        for (int i = 0; i < P_COUNT; ++i) if (x[(size_t) i] != v[(size_t) i]) { const bool ofKick = i <= K_LEVEL || (i >= M_KLOW && i <= M_KMUTE), ofBass = (i >= B_TYPE && i <= B_LEVEL) || i == X_PHASE || (i >= M_BLOW && i <= M_BMUTE), ofMaster = i >= M_LOW && i <= M_LIMIT; if (ofKick) { k = true; b = b || x[X_BOOST] > 0; } else if (ofBass) b = true; else if (! ofMaster) both = true; }
        for (size_t i = 0; i < heard.size(); ++i) { if (k || both) e.heard[i].kick = loop.play (loop.pieces[i], x, bpm, kickOnly, ks, bs); if (b || both) e.heard[i].bass = loop.play (loop.pieces[i], x, bpm, bassOnly, ks, bs); }
        e.mix(); return e;
    }
};
Hearing hear (const Ear&);
Values clean (const float* params);                                      // in range
/** The settings of phase and polarity that make the two low ends add up best, best first, with what each should give in dB. Tried on the recorded sounds, without the engine. `flip`: which polarity turns over. */
struct Way { float gain, degrees; bool flip; }; std::vector<Way> phases (const Ear&);

} // namespace kbb::ears
