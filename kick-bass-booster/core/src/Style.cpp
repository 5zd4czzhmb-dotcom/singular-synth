#include "kbb/Style.h"

namespace kbb {
const std::vector<Style>& styleTable() {
    static const std::vector<Style> all {
        { "Progressive", "Progressive", "Round, controlled kick. Clean bass that rolls without a gap in the low end.", 136, 142, { 0, 5 }, { 8, 90 }, .25f, { -90, -9.5f }, { -66, -23 }, 11, { 100, 260 } },
        { "Twilight", "Twilight", "Driving and dark. Dense basses with a hard edge, busy endings.", 144, 154, { 0, 5 }, { 8, 90 }, .3f, { -90, -9 }, { -52, -17 }, 13, { 95, 215 } },
        { "Forest", "Forest", "Organic and never still. Wooden kicks, basses that move and answer.", 145, 155, { -1, 4.5f }, { 1, 90 }, .3f, { -90, -9 }, { -58, -18 }, 12, { 75, 200 } },
        { "Darkpsy", "Darkpsy", "Deep, tense, distorted. Resonant basses under a kick that lands hard.", 155, 180, { 0, 5 }, { 5, 90 }, .3f, { -90, -8.5f }, { -44, -17 }, 13, { 90, 185 } },
        { "Hi-Tech", "Hi-Tech", "Short and exact. All attack, every note readable at 200 BPM.", 175, 230, { -1, 4 }, { 12, 90 }, .2f, { -90, -7.5f }, { -47, -13 }, 16, { 65, 125 } },
        { "Psycore", "Psycore", "Extreme on purpose. Clipped kicks, broken rhythms, metal.", 190, 260, { 0, 6 }, { 8, 90 }, .35f, { -90, -7.5f }, { -38, -10 }, 16, { 70, 130 } },
        { "Hypnotic", "Zenonesque", "Deep, slow and precise. Little on top, a lot of room, details that turn.", 126, 142, { -2, 3 }, { 0, 90 }, .15f, { -90, -9.5f }, { -68, -21 }, 12, { 95, 230 } },
        { "Classic", "Classic", "The late nineties school. A straight kick, a tight bass between the beats.", 138, 148, { 1, 6 }, { 10, 90 }, .2f, { -90, -9 }, { -50, -18 }, 12, { 110, 240 } },
        { "Experimental", "Experimental", "No rule but the low end. Anything that still holds together.", 120, 200, { -4, 8 }, { 0, 90 }, .4f, { -90, -6 }, { -60, -12 }, 22, { 70, 230 } },
    };
    return all;
}
const Style& styleNamed (std::string_view id) { for (const auto& s : styleTable()) if (s.id == id || s.label == id) return s; return styleTable()[0]; }
} // namespace kbb
