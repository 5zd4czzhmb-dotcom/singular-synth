// C interface between the engine and JavaScript: one module instance is one engine.
#include "kbb/Engine.h"
#include <emscripten/emscripten.h>
using namespace kbb;
#define API extern "C" EMSCRIPTEN_KEEPALIVE
static Engine engine; static float left[4096], right[4096], state[P_COUNT], meter[Engine::kMeters]; static std::string json; static Preview picture;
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
API int kb_meter_count() { return Engine::kMeters; }
API const char* kb_describe() { json = describeJson(); return json.c_str(); }
API const float* kb_kick() { picture = previewKick (state); return picture.wave.data(); }                     // wave, pitch, amp, spectrum, seconds, strongest: one block
API const float* kb_bass (double bpm) { picture = previewBass (state, bpm); return picture.wave.data(); }
API int kb_picture_size() { return (int) (sizeof (Preview) / sizeof (float)); }
