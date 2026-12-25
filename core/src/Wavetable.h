// Band-limited wavetables: every frame is stored as a pyramid of mip levels, one octave of harmonics apart.
#pragma once
#include "Dsp.h"
#include <atomic>
#include <memory>
#include <string>

namespace singular {

constexpr int kFrameSize = 2048, kMipLevels = 11, kMaxFrames = 64, kOriginalTables = 16, kUserTables = 6;
// Table numbers, as stored in presets: 0-15 the original tables, 16-21 the user tables A-F, then the library of Library.cpp.
constexpr int kFirstUser = kOriginalTables, kFirstLibrary = kFirstUser + kUserTables, kTableSlots = 512;

struct Wavetable {
    int frames = 0;
    std::vector<float> data;                     // level -> frame -> size + 3 guard samples
    int offset[kMipLevels] {}, size[kMipLevels] {};

    static int harmonics (int level) { return (kFrameSize / 2) >> level; }
    void allocate (int numFrames);
    void setFrame (int frame, const float* cycle, float fixedGain = 0);   // kFrameSize samples; removes DC, normalises, builds the mips
    static float levelling (const float* cycle);     // the gain setFrame applies by itself
    const float* read (int level, int frame) const { return data.data() + offset[level] + frame * (size[level] + 3); }

    // phase in [0,1)
    static float sample (const float* t, int n, float phase) {
        const float x = phase * (float) n; const int i = (int) x; const float f = x - (float) i;
        const float a = t[i], b = t[i + 1], c = t[i + 2], e = t[i + 3];      // the guard shifts data by one sample
        const float c1 = .5f * (c - a), c2 = a - 2.5f * b + 2.f * c - .5f * e, c3 = .5f * (e - a) + 1.5f * (b - c);
        return ((c3 * f + c2) * f + c1) * f + b;
    }
};

const std::vector<std::string>& tableNames();
const std::string& tableCategory (int table);    // empty for a user table
/** One raw cycle of a factory table at a position, for the displays: builds nothing. n: a power of two. */
bool tableCycle (int table, float position, float* out, int n);

/** The basic waves and every factory table that has been needed so far, shared between engines. A table never changes once it is there. */
class TableBank {
public:
    Wavetable saw, square, triangle, silentUser;
    TableBank(); ~TableBank();
    const Wavetable* get (int table) const { return table >= 0 && table < kTableSlots ? slots[table].load (std::memory_order_acquire) : nullptr; }   // null: not built yet
    void need (int table) const;                 // builds it (a few milliseconds). Never on the audio thread
    void put (int table, std::unique_ptr<Wavetable>) const;      // a table built elsewhere
    void drop (int table) const;                 // only where a single thread uses the bank
private:
    mutable std::atomic<const Wavetable*> slots[kTableSlots] {};
public:
    static std::shared_ptr<const TableBank> shared();
};

// Turns any recording into a table: single cycles are extracted at the detected pitch, or fixed windows when it has none.
std::unique_ptr<Wavetable> tableFromAudio (const float* mono, int numSamples, double sampleRate, std::vector<float>* framesOut = nullptr);
// frames x samplesPerFrame raw cycles -> table. keepLevels: one gain for the whole table instead of levelling each frame
std::unique_ptr<Wavetable> tableFromFrames (const float* cycles, int frames, int samplesPerFrame, bool keepLevels = false);

} // namespace singular
