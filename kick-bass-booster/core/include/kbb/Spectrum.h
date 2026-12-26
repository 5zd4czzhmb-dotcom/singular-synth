#pragma once
#include <array>

namespace kbb {

/** What is in the sound right now, for the analyser of the interface. Not for the audio thread. */
struct Spectrum {
    static constexpr int kSamples = 8192, kBands = 120;                  // 20 Hz to 20 kHz in equal musical steps
    /** Level of each band in dB: a sine at full scale reads 0. The most recent sample is the last one. */
    static std::array<float, kBands> of (const float* samples, double sampleRate);
};

} // namespace kbb
