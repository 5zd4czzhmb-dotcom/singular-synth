#pragma once
// The short way in which the factory sounds are written.
#include "vortex/Params.h"
namespace vortex {
namespace {
using V = std::vector<std::pair<int, float>>;
enum Pace { S1 = 4, S8 = 9, S16 = 11, S16T, S32 };             // choices of the speed of an LFO
struct Op { int n; float ratio, level, mod, a, d, s, r; int wave = Sine; float fb = 0; int mode = PM; float pan = 0, fine = 0; };
V make (int algo, std::initializer_list<Op> ops, V rest) {
    V v { { P_ALGO, (float) algo } }; const auto set = [&] (int o, int f, float x) { v.push_back ({ opParam (o - 1, f), x }); };
    for (auto& o : ops) { set (o.n, op::On, 1); set (o.n, op::Ratio, o.ratio); set (o.n, op::Level, o.level); set (o.n, op::Mod, o.mod); set (o.n, op::A, o.a); set (o.n, op::D, o.d); set (o.n, op::S, o.s); set (o.n, op::R, o.r); set (o.n, op::Wave, (float) o.wave); set (o.n, op::Feedback, o.fb); set (o.n, op::Mode, (float) o.mode); set (o.n, op::Pan, o.pan); set (o.n, op::Fine, o.fine); }
    v.insert (v.end(), rest.begin(), rest.end()); return v;
}
}
}
