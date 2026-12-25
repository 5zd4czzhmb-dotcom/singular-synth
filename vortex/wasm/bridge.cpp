// C interface between the engine and JavaScript: one module instance is one engine.
#include "vortex/Engine.h"
#include <cstring>
#include <emscripten/emscripten.h>
using namespace vortex;
#define API extern "C" EMSCRIPTEN_KEEPALIVE
static Engine engine; static float left[4096], right[4096], state[P_COUNT], display[Engine::kMeters + Engine::kScope]; static std::string json;
API void vx_prepare (double sr) { engine.prepare (sr); }
API float* vx_left() { return left; }
API float* vx_right() { return right; }
API void vx_render (int offset, int n) { engine.render (left + offset, right + offset, n); }
API void vx_param (int i, float v) { engine.setParam (i, v); }
API float* vx_state() { return state; }                      // fill with vx_count values, then vx_load
API void vx_load() { engine.loadState (state); }
API void vx_on (int n, float v) { engine.noteOn (n, v); }
API void vx_off (int n) { engine.noteOff (n); }
API void vx_alloff() { engine.allNotesOff(); }
API void vx_panic() { engine.panic(); }
API void vx_bend (float v) { engine.pitchBend (v); }
API void vx_wheel (float v) { engine.modWheel (v); }
API int vx_count() { return P_COUNT; }
API int vx_display_size() { return Engine::kMeters + Engine::kScope; }
API float* vx_display() { engine.meters (display); const int at = engine.scopePos(); for (int i = 0; i < Engine::kScope; ++i) display[Engine::kMeters + i] = engine.scope()[(at + i) % Engine::kScope]; return display; }
API const char* vx_describe() { json = describeJson(); return json.c_str(); }
