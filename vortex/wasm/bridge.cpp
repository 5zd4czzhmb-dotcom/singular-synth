// C interface between the engine and JavaScript: one module instance is one engine.
#include "vortex/Bass.h"
#include "vortex/Create.h"
#include <algorithm>
#include <cstring>
#include <emscripten/emscripten.h>
using namespace vortex;
#define API extern "C" EMSCRIPTEN_KEEPALIVE
static Engine engine; static float left[4096], right[4096], state[P_COUNT], display[Engine::kMeters + Engine::kScope + 1]; static std::string json;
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
static PhrasePlayer player;
API int vx_display_size() { return Engine::kMeters + Engine::kScope + 1; }      // the last number is the place in the phrase, in ticks, or -1; 100000 more for each part (with the bass, break, return)
API float* vx_display() { engine.meters (display); const int at = engine.scopePos(); for (int i = 0; i < Engine::kScope; ++i) display[Engine::kMeters + i] = engine.scope()[(at + i) % Engine::kScope]; display[Engine::kMeters + Engine::kScope] = player.place() < 0 ? -1.f : (float) (player.place() + 100000 * player.part()); return display; }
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
// The bass of the song: heard in vx_room (mono), or given as text in vx_text. vx_follow (1) makes Generate and the phrases follow it.
static BassMap bassHere; static bool follows = false; static char text[BassMap::kMostBars * 16 + 64];
API char* vx_text() { return text; }
static void tell (const BassMap& m) { const auto s = m.write(); const auto n = std::min (s.size(), sizeof text - 1); std::copy_n (s.data(), n, text); text[n] = 0; }
API int vx_hear (double rate, double bpm) { bassHere = hearBass (room.data(), roomFrames, rate, bpm); room = {}; tell (bassHere); return bassHere.known(); }
API void vx_follow (int on) { bassHere = BassMap::read (text); follows = on != 0 && bassHere.known(); }
static Creator& maker() { if (! creator) creator = std::make_unique<Creator>(); return *creator; }
API void vx_generate (int kind, int seed, int slices) { const SampleRef s { here, given (slices) }; maker().generate (Patch::read (patchBox), kind, (std::uint32_t) seed, locks, here ? &s : nullptr, follows ? &bassHere : nullptr).write (patchBox); }
API void vx_mutate (float amount, int character, float speed, float complexity, float density, int seed, int bass, int slices) { const SampleRef s { here, given (slices) }; maker().mutate (Patch::read (patchBox), { amount, character, speed, complexity, density }, (std::uint32_t) seed, locks, bass != 0, here ? &s : nullptr).write (patchBox); }
// Phrases: the notes go in and out through vx_notes, four numbers each (start, length, key, velocity).
static int notes[kMaxNotes * 4]; static std::vector<std::uint8_t> file; static MorphSound second; static bool morphs = false; static float gain = 1;
static Phrase taken (int n, int bars) { Phrase p; p.bars = bars; for (int i = 0; i < std::min (n, kMaxNotes); ++i) p.notes.push_back ({ std::clamp (notes[4 * i], 0, 32000), std::clamp (notes[4 * i + 1], 1, 32000), (std::uint8_t) std::clamp (notes[4 * i + 2], 0, 127), (std::uint8_t) std::clamp (notes[4 * i + 3], 1, 127) }); return cleanPhrase (std::move (p)); }
static int put (const Phrase& p) { int k = 0; for (const auto& n : p.notes) { notes[k++] = n.at; notes[k++] = n.length; notes[k++] = n.key; notes[k++] = n.velocity; } return (int) p.notes.size(); }
API int* vx_notes() { return notes; }
API void vx_phrase (int n, int bars) { const auto p = taken (n, bars); player.set (p.notes.data(), (int) p.notes.size(), p.bars); }
API void vx_phrase_play (int on) { player.play (on != 0); }
API void vx_play (int offset, int n, double sr, double bpm) { player.render (engine, left + offset, right + offset, n, sr, bpm, 0, false); }
/** seed; n: how many notes are varied, or -1 for a new phrase; slices: how many keys, from root, or 0. Returns how many notes. */
API int vx_compose (int role, int mood, int tonic, int scale, int bars, float density, float wild, int seed, int n, int slices, int root) { const PhraseAsk ask { role, mood, tonic, scale, bars, density, wild }; auto p = n < 0 ? compose (ask, (std::uint32_t) seed) : vary (taken (n, bars), ask, (std::uint32_t) seed); if (slices > 0) p = foldKeys (std::move (p), root, slices); return put (p); }
// The same over the bass of vx_follow: three parts, kept here; vx_part (0 to 2) puts one in vx_notes and gives its size, vx_part_bars its bars. vx_part_set takes one back from vx_notes.
static Parts parts; static Phrase& partOf (int i) { return i == 1 ? parts.away : i == 2 ? parts.back : parts.with; }
API void vx_compose_song (int role, int mood, int tonic, int scale, int bars, float density, float wild, int seed, int slices, int root) { parts = compose (PhraseAsk { role, mood, tonic, scale, bars, density, wild }, (std::uint32_t) seed, bassHere); if (slices > 0) for (int i = 0; i < 3; ++i) partOf (i) = foldKeys (std::move (partOf (i)), root, slices); }
API int vx_part (int i) { return put (partOf (i)); }
API int vx_part_bars (int i) { return partOf (i).bars; }
API void vx_part_set (int i, int n, int bars) { partOf (i) = taken (n, bars); }
API void vx_play_parts (int show) { player.setAway (parts.away.notes.data(), (int) parts.away.notes.size(), parts.away.bars, parts.back.notes.data(), (int) parts.back.notes.size()); player.show (show); }
API int vx_midi_song (double bpm) { const auto plan = bassHere.plan(); file = midiFile (alongSong (parts, plan), (int) plan.size() * 4 * kTicks, bpm, "VORTEX"); return (int) file.size(); }
API int vx_midi (int n, int bars, double bpm) { file = midiFile (taken (n, bars), bpm, "VORTEX"); return (int) file.size(); }
API const std::uint8_t* vx_midi_data() { return file.data(); }
/** The sound to morph to is in vx_patch; 0 removes it. */
API void vx_morph (int on) { morphs = on != 0; if (morphs) { const auto p = Patch::read (patchBox); second = { p.values, p.steps, p.links }; } engine.setMorph (morphs ? &second : nullptr); }
API void vx_blend (float amount) { if (morphs) blend (Patch::read (patchBox), second, amount).write (patchBox); }
/** Records the sound of vx_patch playing the phrase, with the last sample analysed. The audio is left then right in vx_room_data, the sound that plays it in vx_patch, its keys in vx_notes. */
API int vx_record (int n, int bars, double bpm, double rate, int slices, int root) { const SampleRef s { here, given (slices) }; const auto from = Patch::read (patchBox); const auto r = record (from, morphs ? &second : nullptr, here ? &s : nullptr, taken (n, bars), bpm, rate); room = r.left; room.insert (room.end(), r.right.begin(), r.right.end()); replay (from, r.gain, root).write (patchBox); return (int) r.left.size(); }
API int vx_in_order (int bars, int root) { return put (inOrder (bars, root)); }
