// C interface between the engine and JavaScript: one module instance is one engine.
#include "kbb/Match.h"
#include "kbb/Spectrum.h"
#include <algorithm>
#include <emscripten/emscripten.h>
using namespace kbb;
#define API extern "C" EMSCRIPTEN_KEEPALIVE
static Engine engine; static float left[4096], right[4096], state[P_COUNT], meter[Engine::kMeters]; static std::string json; static Preview picture; static std::vector<float> incoming; static SamplePtr sounds[2];
API void kb_prepare (double sr) { engine.prepare (sr); }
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
API const float* kb_kick() { picture = previewKick (state, sounds[0]); return picture.wave.data(); }                     // wave, pitch, amp, spectrum, seconds, strongest: one block
API const float* kb_bass (double bpm) { picture = previewBass (state, bpm, sounds[1]); return picture.wave.data(); }
API const char* kb_match (double bpm) { json = Match::of (state, bpm, sounds[0], sounds[1]).json(); return json.c_str(); }
API int kb_picture_size() { return (int) (sizeof (Preview) / sizeof (float)); }
API float* kb_incoming (int n) { incoming.resize ((size_t) n); return incoming.data(); }                      // fill it, then kb_sample
API int kb_sample (int slot, int n, double rate) {                      // the key it sounds like, or -1 when nothing can be heard; no frames: removes the sound
    const float* one = incoming.data(); auto s = n > 0 ? Sample::make (&one, 1, n, rate) : nullptr; incoming = {}; if (n > 0 && ! s) return -1;
    sounds[slot] = s; engine.setSample ((Engine::Slot) slot, s); return s ? std::clamp (detectNote (*s, 36), 12, 83) : 0;
}
static PatternPtr loop; static Export exported;
API int kb_pattern (int slot, int n) { const std::vector<double> d (incoming.begin(), incoming.begin() + n); loop = Pattern::read (d.data(), n); engine.setPattern (loop, slot); return loop != nullptr; }      // the numbers are in kb_incoming; none: back to the basic loop
API int kb_export (int what, double bpm, double rate) { exported = renderLoop (state, bpm, rate, (Export::What) what, loop, sounds[0], sounds[1]); return (int) exported.left.size(); }
API const float* kb_export_left() { return exported.left.data(); }
API const float* kb_export_right() { return exported.right.data(); }
