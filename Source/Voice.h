// STEMPEL — one drum voice: a stamp strikes a material (physical modelling, modal)
//
//   exciter (the stamp: wood / stone / rubber)  ->  bank of resonating modes (the material)
//                                                +  material noise (fibres, grit, felt)
//   -> "dull" low-pass (a pale print sounds duller) -> brittle gate (breaks in a worn print)
#pragma once
#include <juce_core/juce_core.h>
#include "Params.h"

namespace st
{
struct HitSettings
{
    float pitch = 200.0f, decay = 0.3f;
    int material = matWood, stamp = stampWood;
    float amp = 1.0f;      // velocity x ink volume
    float dull = 0.0f;     // 0 = fresh, 1 = very dull (pale print)
    float brittle = 0.0f;  // 0 = whole, 1 = broken up
    float vel = 1.0f;
};

class Voice
{
public:
    void prepare (double sampleRate);
    void reset();
    void trigger (const HitSettings& h, juce::uint32 seed);
    // adds n samples of mono output to dst
    void render (float* dst, int n);
    bool isActive() const { return active; }
    float getLastLevel() const { return levelFollow; }

private:
    static constexpr int maxModes = 8;
    void updateModeCoefs (float pitchMul);

    float sr = 48000.0f;
    bool active = false;
    int age = 0;

    // modes
    int nModes = 0;
    float freq[maxModes] {}, rr[maxModes] {}, amp[maxModes] {}, inGain[maxModes] {};
    float b1[maxModes] {}, b2[maxModes] {}, y1[maxModes] {}, y2[maxModes] {};
    float pitchDrop = 0.0f, dropEnv = 0.0f, dropCoef = 0.0f;

    // exciter
    int exPos = 0, exLen = 1, exBounceAt = -1, exBounceLen = 1;
    float exAmp = 0.0f, exBounceAmp = 0.0f, exNoise = 0.0f, exNoiseEnv = 0.0f, exNoiseCoef = 0.0f;

    // material noise: band-pass (TPT SVF) on white noise, plus grit impulses
    float nLevel = 0.0f, nEnv = 0.0f, nCoef = 0.0f, nG = 0.1f, nK = 1.0f, ic1 = 0.0f, ic2 = 0.0f;
    float gritRate = 0.0f, gritAmp = 0.0f;
    bool noiseLowpass = false;

    // pale print
    float lpCoef = 1.0f, lp1 = 0.0f, lp2 = 0.0f;
    float brittle = 0.0f, gate = 1.0f, gateTarget = 1.0f;
    int gateCount = 0;

    float outGain = 1.0f, levelFollow = 0.0f;
    int quiet = 0;
    juce::uint32 rng = 1;

    float noise() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (rng & 0xffffff) / 8388607.5f - 1.0f; }
    float uni() { return 0.5f * (noise() + 1.0f); }
};
}
