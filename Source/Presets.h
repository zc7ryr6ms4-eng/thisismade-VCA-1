#pragma once

/** Werkspresets. Indizes beziehen sich auf die Auswahllisten in PluginProcessor.cpp:
    attack  0=.1 1=.3 2=1 3=3 4=10 5=20 6=30 ms
    release 0=.1 1=.3 2=.4 3=.6 4=.8 5=1.2 s 6=auto
    ratio   0=1.5 1=2 2=3 3=4 4=10 5=20 6=X
    os      0=off 1=2x 2=4x */
struct Vca1Preset
{
    const char* name;
    float threshold;   // dB am Regler
    float makeup;      // dB
    int attack;
    int release;
    int ratio;
    float scHpf;       // Hz, 0 = off
    float mix;         // %
    int oversampling;
};

static const Vca1Preset vca1Presets[] = {
    { "default",            0.0f,  0.0f, 4, 6, 3,   0.0f, 100.0f, 0 },
    { "mix bus glue",       0.0f,  2.0f, 6, 6, 1,   0.0f, 100.0f, 0 },
    { "mix bus punch",     -2.0f,  3.0f, 4, 0, 3,   0.0f, 100.0f, 0 },
    { "gentle master",      2.0f,  1.0f, 6, 6, 0,  60.0f, 100.0f, 1 },
    { "master low end safe",0.0f,  2.0f, 6, 6, 1, 120.0f, 100.0f, 1 },
    { "drum bus smash",    -8.0f,  8.0f, 1, 0, 4,  90.0f, 100.0f, 1 },
    { "drum bus parallel", -12.0f, 10.0f, 3, 0, 5,  60.0f,  40.0f, 1 },
    { "drum bus snap",     -5.0f,  4.0f, 6, 1, 3,   0.0f, 100.0f, 0 },
    { "pump",              -10.0f,  6.0f, 6, 0, 4,   0.0f, 100.0f, 0 },
    { "vocal bus",         -4.0f,  3.0f, 4, 1, 2,  80.0f, 100.0f, 0 },
    { "bass tight",        -6.0f,  4.0f, 5, 2, 3,   0.0f, 100.0f, 0 },
    { "keys glue",         -4.0f,  2.0f, 5, 3, 1,   0.0f, 100.0f, 0 },
    { "guitar bus",        -5.0f,  3.0f, 3, 3, 2,  60.0f, 100.0f, 0 },
    { "slow leveler",      -6.0f,  4.0f, 6, 5, 1,  90.0f, 100.0f, 0 },
    { "limit x",           -2.0f,  2.0f, 0, 1, 6,   0.0f, 100.0f, 2 }
};

static const int vca1NumPresets = (int) (sizeof (vca1Presets) / sizeof (vca1Presets[0]));
