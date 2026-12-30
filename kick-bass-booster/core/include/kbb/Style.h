#pragma once
#include <string_view>
#include <vector>

namespace kbb {

/** What a style expects from a kick and a bass. The ranges come from measuring the pairs of the bank style by style (kbb_render --styles), then widened where the style leaves more freedom.
    Smart Mix, the match score and the generator all read them; what is measured always comes first, these only say when a figure is unusual. */
struct Style {
    struct Range { float low, high; };
    std::string_view id, label, about;                                   // id: as written in presets, never changes; label: what is shown
    float slow, fast;                                                    // usual tempo
    Range lead;                                                          // average level of the kick over the bass, dB
    Range attack;                                                        // attack of the kick over the one of the bass, above 2 kHz, dB
    float overlap;                                                       // how much of the low end of the bass may be played over the kick, 0 to 1
    Range mud;                                                           // energy from 180 to 450 Hz against the whole, dB
    Range air;                                                           // energy of the bass above 1 kHz against the whole bass, dB: how clean or how dirty it is
    float ring;                                                          // how far a resonance of the bass may stand out, dB
    Range length;                                                        // of the kick, ms
};
const std::vector<Style>& styleTable();
/** The style of that name, or the first one. */
const Style& styleNamed (std::string_view id);

} // namespace kbb
