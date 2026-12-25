#pragma once
// Audio imported by the user, prepared for playback. Built outside the audio thread, then never changed.
#include <memory>
#include <vector>

namespace vortex {
struct SampleData {
    static constexpr int kPad = 32, kMaxLevels = 7;          // silence around each level, so that reading never leaves the memory
    double rate = 44100; int frames = 0, channels = 0;
    struct Level { int frames = 0; std::vector<float> ch[2]; };
    std::vector<Level> levels;                                 // each level is an octave lower: playing far above the root does not alias
    const float* read (int c) const { return levels[0].ch[channels > 1 ? c : 0].data() + kPad; }
    static std::shared_ptr<const SampleData> make (const float* left, const float* right, int frames, double rate);    // right may be null
};
/** What the engine receives. An empty `data` removes the sample. */
struct SampleRef { std::shared_ptr<const SampleData> data; std::vector<int> slices; };

constexpr int kMaxSlices = 128;
std::vector<int> cleanSlices (std::vector<int>, int frames);                         // sorted, distinct, in range, starting at 0
std::vector<int> gridSlices (int frames, int parts);
std::vector<int> transientSlices (const SampleData&, float sensitivity);             // sensitivity 0..1
void samplePeaks (const SampleData&, double from, double to, int columns, float* minMax);   // 2 values a column
std::shared_ptr<const SampleData> demoSample();                                      // a bar of machine voices and hits, computed
}
