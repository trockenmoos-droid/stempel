#include "Voice.h"
#include <cmath>

namespace st
{
namespace
{
struct MatDef
{
    int n;
    float ratio[8], amp[8], dec[8];
    float hfDamp;                 // high modes die faster
    float noiseLevel, noiseRatio, noiseQ, noiseDec;
    bool noiseLowpass;
    float gritRate, gritAmp;      // sparse impulses into the noise filter (per second)
    float drop;                   // pitch drop at the strike (felt: a soft membrane)
    float gain;
};

// ratios: wood block / marimba-ish bar, stone slab, paper sheet, felt-covered membrane, metal plate
const MatDef mats[numMaterials] = {
    // Holz
    { 5, { 1.0f, 2.57f, 4.21f, 6.13f, 8.52f }, { 1.0f, 0.42f, 0.22f, 0.12f, 0.07f }, { 1.0f, 0.42f, 0.25f, 0.16f, 0.1f },
      2.0f, 0.16f, 3.0f, 1.2f, 0.25f, false, 0.0f, 0.0f, 0.06f, 1.0f },
    // Stein
    { 7, { 1.0f, 1.47f, 2.09f, 2.56f, 3.39f, 4.17f, 5.23f }, { 1.0f, 0.85f, 0.7f, 0.6f, 0.45f, 0.35f, 0.25f },
      { 1.0f, 0.7f, 0.55f, 0.45f, 0.35f, 0.3f, 0.25f },
      1.2f, 0.3f, 3.5f, 0.8f, 0.35f, false, 900.0f, 0.5f, 0.03f, 0.45f },
    // Papier
    { 3, { 1.0f, 1.73f, 2.91f }, { 0.35f, 0.2f, 0.12f }, { 0.5f, 0.35f, 0.25f },
      3.0f, 1.0f, 2.2f, 0.7f, 1.0f, false, 2600.0f, 1.0f, 0.0f, 1.3f },
    // Filz
    { 4, { 1.0f, 1.59f, 2.14f, 2.30f }, { 1.0f, 0.22f, 0.1f, 0.07f }, { 1.0f, 0.3f, 0.18f, 0.14f },
      4.0f, 0.35f, 1.4f, 0.5f, 0.15f, true, 0.0f, 0.0f, 1.6f, 1.1f },
    // Metall
    { 8, { 1.0f, 1.483f, 1.932f, 2.546f, 2.630f, 3.897f, 5.3f, 6.8f }, { 0.9f, 0.8f, 0.75f, 0.7f, 0.65f, 0.5f, 0.4f, 0.3f },
      { 1.0f, 0.95f, 0.9f, 0.85f, 0.8f, 0.7f, 0.6f, 0.5f },
      0.25f, 0.12f, 5.0f, 1.5f, 0.25f, false, 0.0f, 0.0f, 0.0f, 0.4f },
};

struct StampDef { float lenMs, noise, noiseMs, bounceMs, bounceAmp; };
const StampDef stamps[3] = {
    { 1.0f,  0.25f, 2.0f, -1.0f, 0.0f },    // Holzstempel: firm, a little wooden knock
    { 0.25f, 0.5f,  1.5f, -1.0f, 0.0f },    // Steinstempel: hard, bright click
    { 3.5f,  0.0f,  0.0f, 11.0f, 0.25f },   // Gummistempel: soft, round, small rebound
};

inline float t60coef (float seconds, float sr) { return std::exp (-6.9078f / juce::jmax (1.0f, seconds * sr)); }
}

void Voice::prepare (double sampleRate)
{
    sr = (float) sampleRate;
    reset();
}

void Voice::reset()
{
    active = false;
    for (int k = 0; k < maxModes; ++k) y1[k] = y2[k] = 0.0f;
    ic1 = ic2 = lp1 = lp2 = 0.0f;
    nEnv = exNoiseEnv = dropEnv = 0.0f;
    gate = gateTarget = 1.0f;
    levelFollow = 0.0f;
}

void Voice::updateModeCoefs (float pitchMul)
{
    for (int k = 0; k < nModes; ++k)
    {
        const float w = juce::MathConstants<float>::twoPi * juce::jmin (freq[k] * pitchMul, 0.47f * sr) / sr;
        b1[k] = 2.0f * rr[k] * std::cos (w);
        inGain[k] = std::sin (w);
    }
}

void Voice::trigger (const HitSettings& h, juce::uint32 seed)
{
    rng = seed * 2654435761u + 0x9e3779b9u;
    if (rng == 0) rng = 1;
    const auto& m = mats[juce::jlimit (0, numMaterials - 1, h.material)];
    const auto& s = stamps[juce::jlimit (0, 2, h.stamp)];
    const float vel = juce::jlimit (0.05f, 1.0f, h.vel);

    // modes (each print is a little different: tiny detune and level spread)
    nModes = 0;
    for (int k = 0; k < m.n; ++k)
    {
        const float f = h.pitch * m.ratio[k] * (1.0f + 0.004f * noise());
        if (f > 0.45f * sr) break;
        const float T = juce::jmax (0.006f, h.decay * m.dec[k] / (1.0f + m.hfDamp * f / 6000.0f));
        freq[nModes] = f;
        rr[nModes] = t60coef (T, sr);
        b2[nModes] = -rr[nModes] * rr[nModes];
        amp[nModes] = m.amp[k] * (1.0f + 0.12f * noise());
        ++nModes;
    }
    for (int k = nModes; k < maxModes; ++k) y1[k] = y2[k] = 0.0f;
    pitchDrop = m.drop * (0.45f + 0.55f * vel);
    dropEnv = pitchDrop > 0.0f ? 1.0f : 0.0f;
    dropCoef = std::exp (-1.0f / (0.016f * sr));
    updateModeCoefs (1.0f + pitchDrop * dropEnv);

    // the stamp: a pale print strikes softer (longer pulse = fewer highs), a hard hit shorter
    const float lenMs = s.lenMs * (1.0f + 3.0f * h.dull) * (1.3f - 0.3f * vel);
    exLen = juce::jmax (2, (int) (lenMs * 0.001f * sr));
    exAmp = 2.0f / (float) exLen;
    exPos = 0;
    exBounceAt = s.bounceMs > 0 ? (int) (s.bounceMs * 0.001f * sr) : -1;
    exBounceLen = exLen;
    exBounceAmp = s.bounceAmp * exAmp;
    exNoise = s.noise * (1.0f - 0.7f * h.dull) * 0.12f;
    exNoiseEnv = s.noise > 0 ? 1.0f : 0.0f;
    exNoiseCoef = s.noiseMs > 0 ? t60coef (s.noiseMs * 0.001f, sr) : 0.0f;

    // material noise
    nLevel = m.noiseLevel * (0.6f + 0.4f * vel);
    nEnv = 1.0f;
    nCoef = t60coef (juce::jmax (0.01f, h.decay * m.noiseDec), sr);
    const float fc = juce::jlimit (40.0f, 0.42f * sr, h.pitch * m.noiseRatio * (1.0f - 0.6f * h.dull));
    nG = std::tan (juce::MathConstants<float>::pi * fc / sr);
    nK = 1.0f / m.noiseQ;
    noiseLowpass = m.noiseLowpass;
    gritRate = m.gritRate;
    gritAmp = m.gritAmp;

    // a pale print is duller ...
    const float lpHz = 20000.0f * std::pow (0.035f, h.dull);
    lpCoef = lpHz >= 0.45f * sr ? 1.0f : 1.0f - std::exp (-juce::MathConstants<float>::twoPi * lpHz / sr);
    // ... and breaks up
    brittle = juce::jlimit (0.0f, 1.0f, h.brittle);
    gate = gateTarget = 1.0f;
    gateCount = (int) (0.002f * sr);

    outGain = h.amp * m.gain;
    age = 0;
    quiet = 0;
    active = true;
}

void Voice::render (float* dst, int n)
{
    if (! active) return;
    const float gateSm = 1.0f - std::exp (-1.0f / (0.0006f * sr));
    float peak = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        // pitch drop: recompute the mode coefficients every 8 samples while it lasts
        if (dropEnv > 0.001f)
        {
            dropEnv *= dropCoef;
            if ((age & 7) == 0) updateModeCoefs (1.0f + pitchDrop * dropEnv);
        }

        // exciter
        float e = 0.0f;
        if (exPos < exLen)
            e += exAmp * 0.5f * (1.0f - std::cos (juce::MathConstants<float>::twoPi * (float) exPos / (float) exLen));
        if (exBounceAt >= 0 && exPos >= exBounceAt && exPos < exBounceAt + exBounceLen)
            e += exBounceAmp * 0.5f * (1.0f - std::cos (juce::MathConstants<float>::twoPi * (float) (exPos - exBounceAt) / (float) exBounceLen));
        if (exNoiseEnv > 1.0e-4f)
        {
            e += exNoise * exNoiseEnv * noise();
            exNoiseEnv *= exNoiseCoef;
        }
        ++exPos;

        // modes
        float y = 0.0f;
        for (int k = 0; k < nModes; ++k)
        {
            const float v = inGain[k] * e + b1[k] * y1[k] + b2[k] * y2[k];
            y2[k] = y1[k]; y1[k] = v;
            y += amp[k] * v;
        }

        // material noise (+ grit)
        if (nEnv > 1.0e-5f)
        {
            float x = noise() * nEnv;
            if (gritRate > 0.0f && uni() < gritRate / sr * nEnv)
                x += gritAmp * (0.3f + 0.7f * uni()) * (noise() > 0 ? 3.0f : -3.0f);
            // TPT state-variable filter
            const float hp = (x - (nK + nG) * ic1 - ic2) / (1.0f + nG * (nG + nK));
            const float bp = nG * hp + ic1; ic1 = nG * hp + bp;
            const float lp = nG * bp + ic2; ic2 = nG * bp + lp;
            y += nLevel * (noiseLowpass ? lp : bp * 1.4f);
            nEnv *= nCoef;
        }

        // pale print: duller
        lp1 += lpCoef * (y - lp1);
        lp2 += lpCoef * (lp1 - lp2);
        y = lp2;

        // pale print: brittle (short breaks)
        if (brittle > 0.001f)
        {
            if (--gateCount <= 0)
            {
                gateCount = (int) ((0.002f + 0.007f * uni()) * sr);
                gateTarget = uni() < brittle * 0.65f ? 0.04f + 0.3f * uni() : 1.0f;
            }
            gate += gateSm * (gateTarget - gate);
            y *= gate;
        }

        y *= outGain;
        dst[i] += y;
        peak = juce::jmax (peak, std::abs (y));
        ++age;
    }

    levelFollow = juce::jmax (peak, levelFollow * 0.8f);
    // finished?
    if (peak < 2.0e-5f && exPos > exLen + juce::jmax (0, exBounceAt) && nEnv < 1.0e-4f && dropEnv < 0.001f)
    {
        quiet += n;
        if (quiet > (int) (0.02f * sr)) reset();
    }
    else quiet = 0;
    if (age > (int) (15.0f * sr)) reset();
}
}
