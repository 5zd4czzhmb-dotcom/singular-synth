// C interface between the engine and JavaScript: one module instance is one engine.
#include "vortex/Create.h"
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
API void vx_transport (double bpm, double quarters, int playing) { engine.transport (bpm, quarters, playing != 0); }
API void vx_route (int i, int param, float depth) { engine.setRoute (i, cleanRoute (param, depth)); }
API void vx_link (int i, int source, int param, int via) { engine.setLink (i, cleanLink (source, param, via)); }
API int vx_count() { return P_COUNT; }
API int vx_display_size() { return Engine::kMeters + Engine::kScope; }
API float* vx_display() { engine.meters (display); const int at = engine.scopePos(); for (int i = 0; i < Engine::kScope; ++i) display[Engine::kMeters + i] = engine.scope()[(at + i) % Engine::kScope]; return display; }
// Sample: ask for room, write left then right, then commit. The markers go through vx_ints.
static std::vector<float> room; static int roomFrames = 0, ints[kMaxSlices + 1]; static const SampleRef* waiting = nullptr; static std::shared_ptr<const SampleData> here;
API float* vx_room (int frames, int channels) { roomFrames = frames; room.assign ((size_t) (frames * channels), 0.f); return room.data(); }
API int* vx_ints() { return ints; }
static std::vector<int> given (int n) { return { ints, ints + n }; }
static int give (const std::vector<int>& v) { std::copy (v.begin(), v.end(), ints); return (int) v.size(); }
API void vx_service() { delete engine.takeRetired(); if (waiting && engine.readyForSample()) { engine.setSample (waiting); waiting = nullptr; } }
API void vx_commit (int channels, double rate, int slices, int analyse) {
    auto s = SampleData::make (room.data(), channels > 1 ? room.data() + roomFrames : nullptr, roomFrames, rate); room = {}; if (analyse) { here = std::move (s); return; }
    delete waiting; waiting = new SampleRef { std::move (s), given (slices) }; vx_service();
}
API void vx_step (int i) { engine.setStep (i, cleanStep (ints)); }      // the fields are in vx_ints
API void vx_slices (int n) { engine.setSlices (ints, n); }
API int vx_detect (float sensitivity) { return here ? give (transientSlices (*here, sensitivity)) : 0; }
API int vx_demo() { const auto s = demoSample(); room.assign (s->read (0), s->read (0) + s->frames); return s->frames; }        // read it at vx_room_data, 44100 Hz, mono
API float* vx_room_data() { return room.data(); }
API const char* vx_describe() { json = describeJson(); return json.c_str(); }
// Generate and Mutate, on the instance that lives on the page. The sound goes in and out through vx_patch; the sample is the last one analysed, its slices are in vx_ints.
static std::unique_ptr<Creator> creator; static float patchBox[Patch::kFloats]; static Locks locks;
API float* vx_patch() { return patchBox; }
API int vx_patch_size() { return Patch::kFloats; }
API void vx_forget() { here = nullptr; }
API void vx_lock (int areas, int n) { locks = {}; locks.areas = (unsigned) areas; for (int i = 0; i < n; ++i) if (ints[i] >= 0 && ints[i] < P_COUNT) locks.params.set ((size_t) ints[i]); }
static Creator& maker() { if (! creator) creator = std::make_unique<Creator>(); return *creator; }
API void vx_generate (int kind, int seed, int slices) { const SampleRef s { here, given (slices) }; maker().generate (Patch::read (patchBox), kind, (std::uint32_t) seed, locks, here ? &s : nullptr).write (patchBox); }
API void vx_mutate (float amount, int character, float speed, float complexity, float density, int seed, int bass, int slices) { const SampleRef s { here, given (slices) }; maker().mutate (Patch::read (patchBox), { amount, character, speed, complexity, density }, (std::uint32_t) seed, locks, bass != 0, here ? &s : nullptr).write (patchBox); }
