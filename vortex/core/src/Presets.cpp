// Demonstration sounds of phase 1: they only show what the FM engine does. The real library comes later.
#include "vortex/Params.h"
namespace vortex {
namespace {
using V = std::vector<std::pair<int, float>>;
struct Op { int n; float ratio, level, mod, a, d, s, r; int wave = Sine; float fb = 0; int mode = PM; float pan = 0, fine = 0; };
V make (int algo, std::initializer_list<Op> ops, V rest) {
    V v { { P_ALGO, (float) algo } }; const auto set = [&] (int o, int f, float x) { v.push_back ({ opParam (o - 1, f), x }); };
    for (auto& o : ops) { set (o.n, op::On, 1); set (o.n, op::Ratio, o.ratio); set (o.n, op::Level, o.level); set (o.n, op::Mod, o.mod); set (o.n, op::A, o.a); set (o.n, op::D, o.d); set (o.n, op::S, o.s); set (o.n, op::R, o.r); set (o.n, op::Wave, (float) o.wave); set (o.n, op::Feedback, o.fb); set (o.n, op::Mode, (float) o.mode); set (o.n, op::Pan, o.pan); set (o.n, op::Fine, o.fine); }
    v.insert (v.end(), rest.begin(), rest.end()); return v;
}
}
const std::vector<Preset>& demoPresets() {
    static const std::vector<Preset> all {
        { "Turbine Screech", "FM Screech", make (0, { { 1, 1, 1, 0, .001f, .3f, .85f, .05f }, { 2, 3, .95f, 5.5f, .001f, .16f, .45f, .05f }, { 3, 7, .8f, 3.2f, .001f, .09f, .25f, .05f, Sine, .55f } },
            { { P_FOLD, .22f }, { P_DRIVE, .35f }, { P_FTYPE, LP24 }, { P_CUT, 5200 }, { P_RES, .5f }, { P_FENV, 26 }, { P_FD, .14f }, { P_FS, .2f }, { P_PLAY, Mono }, { P_GLIDE, .035f }, { P_PENV, 12 }, { P_PDEC, .03f }, { P_VOLUME, -7 } }) },
        { "Black Gear", "Metallic", make (7, { { 1, 1, 1, 0, .0005f, .9f, 0, .3f }, { 2, 3.53f, 1, 4.6f, .0005f, .5f, 0, .3f }, { 3, 7.13f, .85f, 2.4f, .0005f, .12f, 0, .1f }, { 5, 5.41f, .55f, 0, .0005f, .35f, 0, .2f, Sine, 0, PM, .35f }, { 6, 8.77f, .9f, 3, .0005f, .2f, 0, .1f } },
            { { P_VELFM, .5f }, { P_VOLUME, -4 } }) },
        { "Kick-side Bass", "Psy Bass", make (2, { { 1, 1, 1, 0, .0005f, .14f, 0, .02f, Saw }, { 2, 1, .9f, 1.6f, .0005f, .05f, 0, .02f } },
            { { P_SUB, .0f }, { P_DRIVE, .3f }, { P_FTYPE, LP24 }, { P_CUT, 190 }, { P_RES, .28f }, { P_FENV, 40 }, { P_FD, .085f }, { P_PLAY, Mono }, { P_VOLUME, -4 } }) },
        { "Acid Filament", "Acid", make (2, { { 1, 1, 1, 0, .0005f, .4f, .7f, .03f, Saw }, { 2, 2, .7f, 1.2f, .0005f, .2f, .1f, .03f } },
            { { P_DRIVE, .5f }, { P_FTYPE, LP24 }, { P_CUT, 520 }, { P_RES, .86f }, { P_FENV, 44 }, { P_FD, .19f }, { P_PLAY, Legato }, { P_GLIDE, .06f }, { P_VOLUME, -7 } }) },
        { "Alien Throat", "Alien", make (10, { { 1, 1, 1, 0, .004f, .5f, .8f, .12f, Sine, 0, PM, -.5f }, { 2, 1, .9f, 0, .004f, .5f, .8f, .12f, Sine, 0, PM, .5f, 9 }, { 3, 2, .6f, 0, .004f, .5f, .6f, .12f }, { 4, .5f, .95f, 7, .09f, .5f, .35f, .2f, Triangle }, { 5, 1.5f, .8f, 2.6f, .02f, .25f, .3f, .2f, Sine, .3f, FM } },
            { { P_FTYPE, BP }, { P_CUT, 900 }, { P_RES, .35f }, { P_FENV, 22 }, { P_FA, .06f }, { P_FD, .3f }, { P_FS, .3f }, { P_GLIDE, .09f }, { P_VOLUME, 0 } }) },
        { "Relay Stab", "Hi-Tech Stab", make (9, { { 1, 1, 1, 0, .0005f, .16f, 0, .05f, Square }, { 2, 2, .9f, 3, .0005f, .07f, 0, .05f }, { 3, 5, .7f, 2.2f, .0005f, .04f, 0, .05f }, { 4, 1.5f, .75f, 0, .0005f, .13f, 0, .05f, Saw, 0, PM, .4f }, { 5, 9, .7f, 2, .0005f, .03f, 0, .05f } },
            { { P_DRIVE, .25f }, { P_FTYPE, LP12 }, { P_CUT, 1500 }, { P_RES, .3f }, { P_FENV, 38 }, { P_FD, .09f }, { P_VOLUME, -5 } }) },
        { "Laser Rivet", "Digital Percussion", make (2, { { 1, 1, 1, 0, .0003f, .16f, 0, .04f }, { 2, 2.37f, .8f, 4, .0003f, .03f, 0, .02f } },
            { { P_PENV, 48 }, { P_PDEC, .07f }, { P_DRIVE, .2f }, { P_VOLUME, -4 } }) },
        { "Broken Relay", "Digital Percussion", make (3, { { 1, 1, 1, 0, .0003f, .11f, 0, .04f, Square }, { 2, 6.7f, .9f, 1, .0003f, .2f, .5f, .04f, Sine, .8f, Ring }, { 3, 11.3f, 1, 9, .0003f, .05f, 0, .02f, Sine, 1 } },
            { { P_NOISE, .5f }, { P_FTYPE, HP }, { P_CUT, 420 }, { P_VOLUME, -4 } }) },
        { "Concrete Breath", "Texture", make (5, { { 1, 1, .8f, 0, .8f, 2, .8f, 1.4f, Sine, 0, PM, -.6f, -6 }, { 2, 1.5f, .7f, 0, 1.2f, 2, .7f, 1.4f, Sine, 0, PM, .6f, 7 }, { 3, 2.01f, .6f, 0, .6f, 2, .7f, 1.4f }, { 4, 3.02f, .45f, 0, 1.6f, 2, .7f, 1.4f, Sine, 0, PM, -.8f }, { 6, .5f, .9f, 2.2f, 2.5f, 3, .5f, 2, Triangle, .2f } },
            { { P_NOISE, .3f }, { P_NOISECOL, .45f }, { P_FTYPE, LP12 }, { P_CUT, 3200 }, { P_VOLUME, -6 } }) },
        { "Chaos Coupler", "Experimental FX", make (0, { { 1, 1, 1, 2.8f, .001f, .6f, .7f, .08f }, { 2, 1.41f, .95f, 6, .001f, .8f, .7f, .08f, Sine, .3f }, { 3, .25f, 1, 5, .001f, 1, .8f, .08f, Triangle, 0, FM } },
            { { P_FOLD, .35f }, { P_FTYPE, LP12 }, { P_CUT, 7000 }, { P_PLAY, Mono }, { P_VOLUME, -8 } }) },
        { "Cut Voices", "Vocal Mutation", { { opParam (0, op::On), 0 }, { P_SON, 1 }, { P_SMODE, Slices }, { P_SROOT, 41 }, { P_DRIVE, .3f }, { P_FTYPE, HP }, { P_CUT, 140 }, { P_VOLUME, -6 } }, true },
        { "Reversed Throat", "Vocal Mutation", make (2, { { 1, .5f, .55f, 0, .01f, .5f, .7f, .1f }, { 2, 3, .8f, 3, .02f, .2f, .2f, .1f } }, { { P_SON, 1 }, { P_SREV, 1 }, { P_SLOOP, PingPong }, { P_SEND, .12f }, { P_SROOT, 45 }, { P_FOLD, .25f }, { P_DRIVE, .3f }, { P_VOLUME, -8 } }), true },
        { "Micro Loop Lead", "Glitch", make (2, { { 1, 1, .5f, 0, .001f, .3f, .6f, .05f }, { 2, 5, .8f, 3, .001f, .1f, .2f, .05f } }, { { P_SON, 1 }, { P_SLOOP, Forward }, { P_SSTART, .255f }, { P_SEND, .37f }, { P_SLSTART, .29f }, { P_SLEND, .335f }, { P_SLFADE, .2f }, { P_SROOT, 41 }, { P_DRIVE, .4f }, { P_FTYPE, LP24 }, { P_CUT, 6000 }, { P_RES, .4f }, { P_PLAY, Mono }, { P_VOLUME, -8 } }), true },
        // phase 3: they go through the glitch sequencer
        { "Shredded Turbine", "FM Screech", make (0, { { 1, 1, 1, 0, .001f, .4f, .9f, .05f }, { 2, 2, .9f, 6, .001f, .3f, .6f, .05f, Sine, .4f }, { 3, 5, .8f, 3, .001f, .15f, .4f, .05f } },
            { { P_FOLD, .3f }, { P_DRIVE, .4f }, { P_FTYPE, LP24 }, { P_CUT, 4200 }, { P_RES, .45f }, { P_FENV, 24 }, { P_FD, .2f }, { P_FS, .3f }, { P_PLAY, Mono }, { P_GLIDE, .03f }, { P_MRISE, 1 }, { P_VOLUME, -7 } }), false, 2 },
        { "Zap Colony", "Alien", make (9, { { 1, 1, 1, 0, .001f, .3f, .7f, .08f }, { 2, 1.5f, .9f, 4, .001f, .2f, .4f, .08f }, { 3, 3, .7f, 2, .001f, .1f, .3f, .08f, Sine, .5f }, { 4, .5f, .8f, 0, .001f, .4f, .6f, .08f, Triangle }, { 5, 7.03f, .7f, 3, .001f, .12f, .2f, .08f } },
            { { P_FTYPE, BP }, { P_CUT, 1600 }, { P_RES, .3f }, { P_FENV, 18 }, { P_MWIDTH, .5f }, { P_MDECAY, .3f }, { P_VOLUME, -1 } }), false, 8 },
        { "Micro Surgeon", "Glitch", make (2, { { 1, 1, 1, 0, .001f, .3f, .8f, .04f, Saw }, { 2, 3, .8f, 3, .001f, .1f, .3f, .04f } },
            { { P_DRIVE, .35f }, { P_FTYPE, LP24 }, { P_CUT, 2600 }, { P_RES, .4f }, { P_FENV, 20 }, { P_PLAY, Mono }, { P_MWIDTH, .3f }, { P_VOLUME, -7 } }), false, 6 },
        { "Core Gate", "Glitch", make (2, { { 1, 1, 1, 0, .001f, .5f, .9f, .05f, Square }, { 2, .5f, .9f, 4, .001f, .4f, .7f, .05f }, { 3, 1.01f, .7f, 0, .001f, .5f, .9f, .05f, Saw }, { 4, 9, .6f, 1.5f, .001f, .1f, .3f, .05f } },
            { { P_DRIVE, .55f }, { P_FTYPE, LP24 }, { P_CUT, 3400 }, { P_RES, .35f }, { P_VOLUME, -9 } }), false, 10 },
        { "Relay Tongue", "Vocal Mutation", { { opParam (0, op::On), 0 }, { P_SON, 1 }, { P_SMODE, Slices }, { P_SROOT, 41 }, { P_DRIVE, .35f }, { P_FTYPE, HP }, { P_CUT, 130 }, { P_MWIDTH, .25f }, { P_VOLUME, -6 } }, true, 4 },
        { "Grain Organism", "Texture", make (5, { { 1, 1, .8f, 0, .3f, 2, .8f, 1 }, { 2, 1.5f, .7f, 0, .5f, 2, .7f, 1, Sine, 0, PM, .5f, 7 }, { 3, 2.01f, .6f, 0, .3f, 2, .7f, 1, Sine, 0, PM, -.5f }, { 6, .5f, .9f, 3, .8f, 3, .5f, 1, Triangle, .3f } },
            { { P_NOISE, .25f }, { P_FTYPE, LP12 }, { P_CUT, 4200 }, { P_MWIDTH, .8f }, { P_VOLUME, -9 } }), false, 7 },
        // made for one long note: the sequencer plays it again, step by step
        { "Long Relay", "FM Screech", make (0, { { 1, 1, 1, 0, .0005f, .14f, .25f, .05f }, { 2, 3, .95f, 5, .0005f, .1f, .3f, .05f, Sine, .2f }, { 3, 7, .75f, 3, .0005f, .06f, .15f, .05f, Sine, .4f } },
            { { P_FOLD, .2f }, { P_DRIVE, .35f }, { P_FTYPE, LP24 }, { P_CUT, 4600 }, { P_RES, .45f }, { P_FENV, 26 }, { P_FD, .09f }, { P_FS, .1f }, { P_PLAY, Mono }, { P_GLIDE, .02f }, { P_MSWEEP, .5f }, { P_VOLUME, -4 } }), false, 14 },
        { "Long Acid", "Acid", make (2, { { 1, 1, 1, 0, .0005f, .16f, .3f, .04f, Saw }, { 2, 2, .7f, 1.4f, .0005f, .1f, .1f, .03f } },
            { { P_DRIVE, .5f }, { P_FTYPE, LP24 }, { P_CUT, 3400 }, { P_RES, .5f }, { P_FENV, 20 }, { P_FD, .1f }, { P_PLAY, Mono }, { P_GLIDE, .045f }, { P_MRES, .85f }, { P_MSWEEP, .75f }, { P_VOLUME, -3 } }), false, 15 },
        { "Frequency Cutter", "Glitch", make (1, { { 1, 1, 1, 0, .001f, .5f, .8f, .05f, Saw }, { 2, 2, .8f, 2.5f, .001f, .2f, .4f, .05f }, { 4, 3.01f, .8f, 0, .001f, .4f, .7f, .05f, Square, 0, PM, .3f }, { 5, 7.02f, .85f, 4, .001f, .15f, .4f, .05f, Sine, .4f } },
            { { P_DRIVE, .35f }, { P_FTYPE, LP12 }, { P_CUT, 9000 }, { P_MWIDTH, .3f }, { P_MRES, .6f }, { P_VOLUME, -7 } }), false, 16 },
        { "Core Rush", "Hi-Tech Stab", make (9, { { 1, 1, 1, 0, .0005f, .09f, 0, .03f, Square }, { 2, 2, .9f, 3.4f, .0005f, .05f, 0, .03f }, { 3, 5, .7f, 2.4f, .0005f, .03f, 0, .03f }, { 4, 1.5f, .75f, 0, .0005f, .08f, 0, .03f, Saw, 0, PM, .3f }, { 5, 9, .7f, 2.4f, .0005f, .03f, 0, .03f } },
            { { P_DRIVE, .4f }, { P_FTYPE, LP12 }, { P_CUT, 2400 }, { P_RES, .3f }, { P_FENV, 34 }, { P_FD, .06f }, { P_PENV, 7 }, { P_PDEC, .02f }, { P_VOLUME, -2 } }), false, 17 },
        // spectral engine and effects
        { "Frozen Relay", "Texture", make (5, { { 1, 1, .8f, 0, .02f, 2, .8f, .8f }, { 2, 1.5f, .7f, 0, .05f, 2, .7f, .8f, Sine, 0, PM, .5f, 6 }, { 3, 2.01f, .6f, 0, .02f, 2, .7f, .8f, Sine, 0, PM, -.5f }, { 4, 5.03f, .5f, 0, .02f, 1, .6f, .8f }, { 6, .5f, .9f, 5, .05f, .6f, .7f, .8f, Triangle, .4f } },
            { { P_SPC, 1 }, { P_SPCSIZE, 2 }, { P_SPCFREEZE, 1 }, { P_SPCMOVE, .75f }, { P_SPCRATE, 4 }, { P_SPCDENS, .35f }, { P_REVMIX, .3f }, { P_REVDECAY, 2.5f }, { P_VOLUME, -5 } }) },
        { "Spectral Throat", "Alien", make (10, { { 1, 1, 1, 0, .002f, .5f, .8f, .1f, Saw, 0, PM, -.4f }, { 2, 1, .8f, 0, .002f, .5f, .8f, .1f, Saw, 0, PM, .4f, 8 }, { 4, .5f, .9f, 4, .01f, .4f, .5f, .1f }, { 5, 3, .7f, 2, .01f, .2f, .3f, .1f } },
            { { P_FTYPE, LP24 }, { P_CUT, 4200 }, { P_RES, .3f }, { P_SPC, 1 }, { P_SPCSIZE, 1 }, { P_SPCFORM, 9 }, { P_SPCSTRETCH, .18f }, { P_SPCMOVE, .5f }, { P_SPCRATE, 3 }, { P_PHASMIX, .4f }, { P_DLYMIX, .22f }, { P_VOLUME, -6 } }) },
        { "Scrambled Core", "Glitch", make (0, { { 1, 1, 1, 0, .0005f, .2f, .5f, .05f }, { 2, 2, .95f, 5, .0005f, .15f, .5f, .05f, Sine, .3f }, { 3, 5, .8f, 3, .0005f, .08f, .3f, .05f } },
            { { P_DRIVE, .4f }, { P_SPC, 1 }, { P_SPCSIZE, 0 }, { P_SPCSCRAM, .7f }, { P_SPCRATE, 4 }, { P_CRUSHMIX, .35f }, { P_CRUSHBITS, 7 }, { P_CRUSHRATE, 14000 }, { P_DLYMIX, .2f }, { P_DLYFB, .35f }, { P_VOLUME, -5 } }), false, 14 },
        { "Comb Insect", "Metallic", make (2, { { 1, 1, 1, 0, .0003f, .05f, 0, .03f, Square }, { 2, 7.13f, .9f, 6, .0003f, .03f, 0, .03f, Sine, .7f } },
            { { P_NOISE, .3f }, { P_PENV, 24 }, { P_PDEC, .015f }, { P_COMBMIX, .75f }, { P_COMBTUNE, 12 }, { P_COMBRING, .55f }, { P_DLYMIX, .3f }, { P_DLYTIME, 5 }, { P_REVMIX, .15f }, { P_REVDECAY, .8f }, { P_VOLUME, 0 } }) },
        { "Echo Cutter", "Hi-Tech Stab", make (9, { { 1, 1, 1, 0, .0005f, .1f, 0, .04f, Square }, { 2, 2, .9f, 3.2f, .0005f, .05f, 0, .04f }, { 3, 5, .7f, 2, .0005f, .03f, 0, .04f }, { 4, 1.5f, .75f, 0, .0005f, .09f, 0, .04f, Saw, 0, PM, .3f }, { 5, 9, .7f, 2, .0005f, .03f, 0, .04f } },
            { { P_DRIVE, .3f }, { P_FTYPE, LP12 }, { P_CUT, 2200 }, { P_FENV, 34 }, { P_FD, .07f }, { P_DLYMIX, .45f }, { P_DLYTIME, 5 }, { P_DLYFB, .55f }, { P_DLYTONE, .25f }, { P_DLYDUCK, .6f }, { P_REVMIX, .18f }, { P_REVDECAY, .9f }, { P_VOLUME, -3 } }) },
        { "Crushed Cathedral", "Experimental FX", make (0, { { 1, 1, 1, 0, .001f, .25f, .3f, .1f }, { 2, 1.41f, .9f, 5, .001f, .3f, .4f, .1f, Sine, .3f }, { 3, 3.7f, .8f, 3, .001f, .1f, .2f, .1f } },
            { { P_FXORDER, 1 }, { P_REVMIX, .5f }, { P_REVSIZE, .8f }, { P_REVDECAY, 3.5f }, { P_REVDUCK, .5f }, { P_CRUSHMIX, .7f }, { P_CRUSHBITS, 5 }, { P_CRUSHRATE, 8000 }, { P_PUNCHAMT, .4f }, { P_VOLUME, -11 } }) },
        { "Smeared Voices", "Vocal Mutation", { { opParam (0, op::On), 0 }, { P_SON, 1 }, { P_SMODE, Slices }, { P_SROOT, 41 }, { P_DRIVE, .2f }, { P_FTYPE, HP }, { P_CUT, 140 }, { P_SPC, 1 }, { P_SPCSIZE, 2 }, { P_SPCBLUR, .5f }, { P_SPCFORM, -4 }, { P_REVMIX, .2f }, { P_VOLUME, -5 } }, true },
        { "Rolling Pressure", "Psy Bass", make (2, { { 1, 1, 1, 0, .0005f, .12f, 0, .02f, Saw }, { 2, 1, .9f, 2, .0005f, .045f, 0, .02f } },
            { { P_DRIVE, .35f }, { P_FTYPE, LP24 }, { P_CUT, 210 }, { P_RES, .25f }, { P_FENV, 42 }, { P_FD, .07f }, { P_PLAY, Mono }, { P_PUNCHAMT, .35f }, { P_EQLOW, 2 }, { P_EQMID, 2 }, { P_WIDEMONO, 200 }, { P_VOLUME, -8 } }) },
    };
    return all;
}
}
