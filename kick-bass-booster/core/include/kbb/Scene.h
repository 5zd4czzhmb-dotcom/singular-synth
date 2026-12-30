#pragma once
#include "Params.h"
#include <array>
#include <memory>

namespace kbb {

/** What stands between the knobs and the sound: the four macros and the two morphs. Never changes once made: an edit makes a new one.
    Its own controls (`w_...`) are ordinary parameters, so the host can automate them. At 0 they leave every value exactly as it is. */
struct Scene {
    static constexpr int kMacros = 4, kMost = 24;
    struct Route { int param; float amount; };                           // how far the parameter moves, from 0 to 1 as the host counts, when the macro is at 100 %; the other way below 0
    std::array<std::vector<Route>, kMacros> routes;
    bool toKick = false, toBass = false; std::vector<float> goal;        // the sounds the morphs lead to: P_COUNT values, those of the kick, those of the bass

    static const Scene& standard();                                      // the assignments a new instance starts with
    /** May this parameter be moved by a macro? Only what glides: no lists, nothing of the scene itself. */
    static bool movable (int param);
    static bool ofKick (int param), ofBass (int param);                   // what a morph changes: the sound itself, not the note, the mix or the groove
    /** From knobs to what is heard. Allocates nothing. */
    void apply (float* values) const;

    /** From and to a plain list of numbers: for each macro its count of routes, then pairs (parameter, amount); then 1 and pairs (count first) for the kick, or 0; the same for the bass. Null when the list makes no sense. */
    static std::shared_ptr<const Scene> read (const double* data, int count);
    std::vector<double> write() const;
};
using ScenePtr = std::shared_ptr<const Scene>;

} // namespace kbb
