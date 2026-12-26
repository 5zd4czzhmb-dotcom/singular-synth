#pragma once
#include <array>

namespace kbb {

/** Something the groove plays, `offset` samples after the start of the block. */
struct GrooveEvent { enum Kind { kick, bass, bassOff } kind; int offset; float velocity; };

/** The built-in groove: follows a position given in quarter notes and gives each hit its exact sample.
    A first version on purpose: fixed patterns that repeat every beat. The editable sequencer of phase 3 takes its place. */
class Groove {
public:
    static constexpr int kMax = 64;                                     // events per call
    void reset() { running = false; sounding = false; next = 0; }
    /** `quarters`: position of the first sample; `perSample`: quarter notes per sample. Returns the number of events written, in order. */
    int run (int pattern, float gate, double quarters, double perSample, int samples, std::array<GrooveEvent, kMax>& out);
    bool bassSounding() const { return sounding; }
    /** Bass steps of a pattern inside one beat, in quarter notes; `length` is the step itself. */
    static int steps (int pattern, std::array<double, 4>& at, double& length);
private:
    double next = 0, offAt = 0; bool running = false, sounding = false;
};

} // namespace kbb
