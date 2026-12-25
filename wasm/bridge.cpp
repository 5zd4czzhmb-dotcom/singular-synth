// C interface between the engine and JavaScript. One module instance = one engine (plus display helpers).
#include "singular/Engine.h"
#include "../core/src/Wavetable.h"
#include <cstring>
#include <emscripten/emscripten.h>
using namespace singular;
#define API extern "C" EMSCRIPTEN_KEEPALIVE

static Engine engine;
static float outL[4096], outR[4096], state[P_COUNT], scratch[4096], snapshot[P_COUNT + SrcCount + Engine::kMeters + 128 + 17];
static std::unique_ptr<Wavetable> user[kUserTables], incoming;
static std::vector<float> import_, frames_;
static std::string json;

API void sg_prepare (double sr) { engine.prepare (sr); }
API float* sg_left() { return outL; }
API float* sg_right() { return outR; }
API void sg_render (int n) { engine.render (outL, outR, n > 4096 ? 4096 : n); }
API void sg_param (int i, float v) { engine.setParam (i, v); }
API float* sg_state() { return state; }                       // fill with P_COUNT values, then call sg_load
API void sg_load() { engine.loadState (state); }
API void sg_note_on (int n, float v) { engine.noteOn (n, v); }
API void sg_note_off (int n) { engine.noteOff (n); }
API void sg_notes_off() { engine.allNotesOff(); }
API void sg_panic() { engine.panic(); }
API void sg_preview (int n, float s, int seq) { engine.preview (n, s, seq != 0); }
API void sg_bend (float b) { engine.pitchBend (b); }
API void sg_wheel (float w) { engine.modWheel (w); }
API void sg_pressure (float w) { engine.pressure (w); }
API void sg_transport (double bpm, int playing) { engine.setTransport (bpm, playing != 0, playing ? engine.beatPosition() : 0); }
API int sg_count() { return P_COUNT; }
API int sg_snapshot_size() { return P_COUNT + SrcCount + Engine::kMeters + 128 + 17; }
API float* sg_snapshot() {
    std::memcpy (snapshot, engine.liveNorms(), sizeof (float) * P_COUNT); std::memcpy (snapshot + P_COUNT, engine.liveSources(), sizeof (float) * SrcCount);
    engine.meters (snapshot + P_COUNT + SrcCount); std::memcpy (snapshot + P_COUNT + SrcCount + Engine::kMeters, engine.noteLights(), sizeof (float) * 128); std::memcpy (snapshot + P_COUNT + SrcCount + Engine::kMeters + 128, engine.noteStarts(), sizeof (float) * 17); return snapshot;
}
API const char* sg_table() { json = paramTableJson(); return json.c_str(); }

static void install (int slot, std::unique_ptr<Wavetable> t) { engine.swapUserTable (slot, t.get()); user[slot] = std::move (t); }
API float* sg_import (int n) { import_.assign ((size_t) n, 0.f); return import_.data(); }
// Returns the number of cycles found; they can be read back (2048 samples each) from sg_frames to be stored in a preset.
API int sg_table_from_audio (int slot, double sr) { frames_.clear(); auto t = tableFromAudio (import_.data(), (int) import_.size(), sr, &frames_); if (! t) return 0; const int f = t->frames; install (slot, std::move (t)); return f; }
API int sg_table_from_frames (int slot, int frames, int size, int keep) { auto t = tableFromFrames (import_.data(), frames, size, keep != 0); if (! t) return 0; install (slot, std::move (t)); return frames; }
API float* sg_frames() { return frames_.data(); }
API void sg_table_clear (int slot) { install (slot, nullptr); }

// Factory tables are built on demand, by the page: the audio thread only receives the finished data.
static const TableBank& bank() { static const auto b = TableBank::shared(); return *b; }
API void sg_here (int yes) { engine.buildTablesHere (yes != 0); }
API int sg_build (int table) { bank().need (table); const auto* t = bank().get (table); return t ? t->frames : 0; }
API const float* sg_built (int table) { return bank().get (table)->data.data(); }
API int sg_built_size (int table) { return (int) bank().get (table)->data.size(); }
API float* sg_receive (int frames) { incoming = std::make_unique<Wavetable>(); incoming->allocate (frames); return incoming->data.data(); }
API void sg_received (int table) { if (! bank().get (table)) bank().put (table, std::move (incoming)); incoming.reset(); }
API void sg_drop (int table) { bank().drop (table); }

static const Wavetable* const* users() { static const Wavetable* u[kUserTables]; for (int i = 0; i < kUserTables; ++i) u[i] = user[i].get(); return u; }
API float* sg_view_osc (int osc, int n) { oscillatorPreview (state, osc, users(), scratch, n); return scratch; }
API float* sg_view_table (int table, float pos, int n) { tablePreview (table, pos, users(), scratch, n); return scratch; }
API float* sg_view_filter (int type, float cut, float res, float mix, float morph, int n) { filterResponse (type, cut, res, mix, morph, scratch, n); return scratch; }
API float* sg_view_triggers (int slot, double from, double to, int max, int* count) { static float ev[4 * 128]; *count = triggerPreview (state, slot, from, to, ev, max > 128 ? 128 : max); return ev; }
API int* sg_int() { static int i; return &i; }
