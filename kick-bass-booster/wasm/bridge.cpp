// C interface between the engine and JavaScript: one module instance is one engine.
#include "kbb/Make.h"
#include "kbb/Spectrum.h"
#include <algorithm>
#include <emscripten/emscripten.h>
using namespace kbb;
#define API extern "C" EMSCRIPTEN_KEEPALIVE
static Engine engine; static float left[4096], right[4096], state[P_COUNT], meter[Engine::kMeters]; static std::string json; static Preview picture; static std::vector<float> incoming; static SamplePtr sounds[2];
API void kb_prepare (double sr) { engine.prepare (sr); }
static int lane = -1; API void kb_only (int which) { lane = which; engine.only (which); }      // see Engine::only; before kb_prepare
API float* kb_left() { return left; }
API float* kb_right() { return right; }
API void kb_render (int n) { engine.render (left, right, n); }
API void kb_param (int i, float v) { engine.setParam (i, v); }
API int kb_count() { return P_COUNT; }
API float* kb_state() { return state; }                                // fill it, then kb_load, kb_kick or kb_bass
API void kb_load() { engine.loadState (state); }
API void kb_on (int n, float v) { engine.noteOn (n, v); }
API void kb_off (int n) { engine.noteOff (n); }
API void kb_quiet() { engine.releaseAll(); }
API void kb_tempo (double bpm) { engine.transport (bpm, 0, false); }
API void kb_play (int on) { engine.preview (on != 0); }
API float* kb_meters() { engine.meters (meter); return meter; }
API const float* kb_recent() { static float last[Spectrum::kSamples]; engine.recent (last, Spectrum::kSamples); return last; }
API int kb_recent_size() { return Spectrum::kSamples; }
API const float* kb_spectrum (double rate) { static std::array<float, Spectrum::kBands> bands; bands = Spectrum::of (incoming.data(), rate); return bands.data(); }      // of kb_recent_size() samples put in kb_incoming
API int kb_spectrum_size() { return Spectrum::kBands; }
API int kb_meter_count() { return Engine::kMeters; }
API const char* kb_describe() { json = describeJson(); return json.c_str(); }
static ScenePtr scene; static float heard[P_COUNT];
static const float* asHeard() { std::copy_n (state, P_COUNT, heard); (scene ? *scene : Scene::standard()).apply (heard); return heard; }      // the knobs, then the macros and morphs
API const float* kb_heard() { return asHeard(); }
API const float* kb_kick() { picture = previewKick (asHeard(), sounds[0]); return picture.wave.data(); }                     // wave, pitch, amp, spectrum, seconds, strongest: one block
API const float* kb_bass (double bpm) { picture = previewBass (asHeard(), bpm, sounds[1]); return picture.wave.data(); }
API int kb_picture_size() { return (int) (sizeof (Preview) / sizeof (float)); }
API float* kb_incoming (int n) { incoming.resize ((size_t) n); return incoming.data(); }                      // fill it, then kb_sample
API int kb_sample (int slot, int n, double rate) {                      // the key it sounds like, or -1 when nothing can be heard; no frames: removes the sound
    const float* one = incoming.data(); auto s = n > 0 ? Sample::make (&one, 1, n, rate) : nullptr; incoming = {}; if (n > 0 && ! s) return -1;
    sounds[slot] = s; engine.setSample ((Engine::Slot) slot, s); return s ? std::clamp (detectNote (*s, 36), 12, 83) : 0;
}
static PatternPtr loop; static Export exported;
API int kb_pattern (int slot, int n) { const std::vector<double> d (incoming.begin(), incoming.begin() + n); loop = Pattern::read (d.data(), n); engine.setPattern (loop, slot); return loop != nullptr; }      // the numbers are in kb_incoming; none: back to the basic loop
API int kb_export (int what, double bpm, double rate) { exported = renderLoop (asHeard(), bpm, rate, (Export::What) what, loop, sounds[0], sounds[1], lane); return (int) exported.left.size(); }
API const float* kb_export_left() { return exported.left.data(); }
API const float* kb_export_right() { return exported.right.data(); }
API void kb_scene (int n) { scene = n > 0 ? Scene::read (std::vector<double> (incoming.begin(), incoming.begin() + n).data(), n) : nullptr; engine.setScene (scene); }      // the numbers are in kb_incoming; none: the standard one
// ---- the assistants. Style: its place in styleTable()
static const Style& styleAt (int k) { return styleTable()[(size_t) std::clamp (k, 0, (int) styleTable().size() - 1)]; }
API const char* kb_hear (double bpm, int style) { json = toJson (Hearing::of (asHeard(), bpm, loop, sounds[0], sounds[1]), styleAt (style)); return json.c_str(); }
API const char* kb_smart (double bpm, int style) { json = Smart::of (asHeard(), bpm, styleAt (style), loop, sounds[0], sounds[1]).json(); return json.c_str(); }
API const char* kb_make (double bpm, int style) {                        // the wish is in kb_incoming: kick, bass, near, wild, intensity, complexity, aggression, organic, clean, variation, type, seed, count
    const auto& w = incoming; if (w.size() < 13) return "[]"; Make::Wish x; x.style = styleAt (style).id; x.kick = w[0] > 0; x.bass = w[1] > 0; x.near = w[2] > 0; x.wild = w[3] > 0; x.intensity = w[4]; x.complexity = w[5]; x.aggression = w[6]; x.organic = w[7]; x.clean = w[8]; x.variation = w[9]; x.type = (int) w[10]; x.seed = (unsigned) w[11]; x.count = (int) w[12]; x.alone = lane >= 0; json = Make::json (Make::of (state, bpm, x, sounds[0], sounds[1])); return json.c_str();
}
API const float* kb_scores (double bpm, int style, int kicks, int n) {   // kb_incoming: for each sound its count, then pairs (parameter, value). Seven numbers each: the score and its parts
    static std::vector<float> out; std::vector<std::vector<std::pair<int, float>>> list; for (int i = 0; i < n;) { std::vector<std::pair<int, float>> one; for (int k = (int) incoming[(size_t) i++]; k > 0 && i + 1 < n; --k, i += 2) one.push_back ({ (int) incoming[(size_t) i], incoming[(size_t) i + 1] }); list.push_back (std::move (one)); }
    out.clear(); for (const auto& s : scoreAgainst (asHeard(), kicks != 0, list, bpm, styleAt (style))) { out.push_back (s.total); for (float p : s.parts) out.push_back (p); } return out.data();
}
API const float* kb_filter (float hz, int count) { static std::vector<float> out; out = filterResponse (asHeard(), hz, count); return out.data(); }
