#pragma once
#include <cstdint>
#include <memory>

namespace kbb {

/** The sounds of the fills. The order is the one saved in loops: new ones go at the end. */
enum class DrumKind { snare, clap, tom, perc, hat, zap, impact, riser, count };

/** One hit of a drum: a falling tone, filtered noise, or both. Runs at the rate of the host. */
class DrumVoice {
public:
    DrumVoice(); ~DrumVoice();
    /** seconds: how long the note is; the riser grows over it, the others ring as long as they do. longer: stretches the ringing. */
    void start (DrumKind, float semitones, float velocity, float seconds, float longer, float rate);
    void stop();                                                        // short fade
    void reset();
    bool active() const;
    DrumKind kind() const;
    float next();
    float side() const;                                                 // how far to the side it stands, -1 to 1
private:
    struct State; std::unique_ptr<State> state;
};

} // namespace kbb
