#include "kbb/Scene.h"
#include <algorithm>
#include <cmath>

namespace kbb {

const Scene& Scene::standard() {
    static const Scene s = [] {
        Scene x;                                                         // to the right: harder; to the left: rounder, down to a warm and quiet sound
        x.routes[0] = { { K_DRIVE, .3f }, { K_AGGR, .4f }, { K_CLICK, .25f }, { K_PUNCH, .25f }, { K_TRANS, .15f }, { K_WARM, -.5f }, { K_BRIGHT, .08f } };
        x.routes[1] = { { B_DRIVE, .3f }, { B_AGGR, .35f }, { B_RES, .22f }, { B_FENV, .12f }, { B_PUNCH, .3f }, { B_WARM, -.5f }, { B_BRIGHT, .08f } };
        x.routes[2] = { { G_SWING, .35f }, { G_HUMAN, .3f }, { G_GATE, -.25f }, { B_GLIDE, .08f } };
        x.routes[3] = { { B_CUTOFF, .14f }, { X_BOOST, .3f }, { M_SAT, .3f }, { M_TRANS, .15f }, { G_FILL, .5f }, { D_LEVEL, .06f }, { B_MOVE, .25f } };
        return x;
    }();
    return s;
}
bool Scene::movable (int i) { return i >= 0 && i < W_KICK && paramTable()[(size_t) i].curve != Curve::choice; }
bool Scene::ofKick (int i) { return i >= K_START && i <= K_LEVEL; }
bool Scene::ofBass (int i) { return i >= B_TYPE && i <= B_LEVEL && i != B_ROOT; }

void Scene::apply (float* v) const {
    for (int side = 0; side < 2; ++side) {
        const float way = std::clamp (v[side ? W_BMORPH : W_KMORPH], 0.f, 1.f); if (way <= 0 || ! (side ? toBass : toKick) || (int) goal.size() != P_COUNT) continue;
        for (int i = side ? B_TYPE : K_START; i <= (side ? B_LEVEL : K_LEVEL); ++i) {
            if (! (side ? ofBass (i) : ofKick (i))) continue;
            const float to = goal[(size_t) i]; if (v[i] == to) continue;
            if (paramTable()[(size_t) i].curve == Curve::choice) { if (way >= .5f) v[i] = to; }      // a list has nothing in between: it changes half way, at the next note
            else { const float a = toNormalised (i, v[i]); v[i] = way >= 1 ? to : toReal (i, a + way * (toNormalised (i, to) - a)); }
        }
    }
    for (int m = 0; m < kMacros; ++m) if (const float push = std::clamp (v[W_KICK + m], -1.f, 1.f); push != 0) for (const auto& r : routes[(size_t) m]) v[r.param] = toReal (r.param, toNormalised (r.param, v[r.param]) + push * r.amount);
}

ScenePtr Scene::read (const double* d, int count) {
    auto s = std::make_shared<Scene>(); int i = 0; const auto next = [&] { return i < count ? d[i++] : -1.; };
    for (auto& list : s->routes) { const double n = next(); if (! (n >= 0 && n <= kMost)) return nullptr; for (int k = 0; k < (int) n; ++k) { const double p = next(), a = next(); if (movable ((int) p) && std::isfinite (a) && a != 0) list.push_back ({ (int) p, (float) std::clamp (a, -1., 1.) }); } }
    for (const auto& p : paramTable()) s->goal.push_back (p.def);
    for (int side = 0; side < 2; ++side) { const double n = next(); if (! (n >= 0 && n <= (double) (int) P_COUNT)) return nullptr; if (n > 0) (side ? s->toBass : s->toKick) = true; for (int k = 0; k < (int) n; ++k) { const int p = (int) next(); const double v = next(); if (side ? ofBass (p) : ofKick (p)) s->goal[(size_t) p] = sanitise (p, (float) v); } }
    return s;
}
std::vector<double> Scene::write() const {
    std::vector<double> d; for (const auto& list : routes) { d.push_back ((double) list.size()); for (auto r : list) { d.push_back (r.param); d.push_back ((double) r.amount); } }
    for (int side = 0; side < 2; ++side) { if (! (side ? toBass : toKick)) { d.push_back (0); continue; } std::vector<int> mine; for (int i = 0; i < P_COUNT; ++i) if (side ? ofBass (i) : ofKick (i)) mine.push_back (i); d.push_back ((double) mine.size()); for (int i : mine) { d.push_back (i); d.push_back ((double) goal[(size_t) i]); } }
    return d;
}

} // namespace kbb
