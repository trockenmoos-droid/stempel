#include "Params.h"

namespace st
{
using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using APB = juce::AudioParameterBool;
using API = juce::AudioParameterInt;
using NR = juce::NormalisableRange<float>;

juce::StringArray materialNames() { return { "Holz", "Stein", "Papier", "Filz", "Metall" }; }
juce::StringArray stampNames()    { return { "Holzstempel", "Steinstempel", "Gummistempel" }; }
juce::StringArray modeNames()     { return { "von Hand / MIDI", "alle n Takte", "Zufall", "wenn leer" }; }

static NR skewed (float lo, float hi, float centre)
{
    NR r (lo, hi);
    r.setSkewForCentre (centre);
    return r;
}

static juce::String secs (float v, int)
{
    if (v < 1.0f) return juce::String (juce::roundToInt (v * 1000.0f)) + " ms";
    return juce::String (v, 2) + " s";
}
static juce::String pct (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; }
static juce::String hz (float v, int)
{
    return v < 1000.0f ? juce::String (juce::roundToInt (v)) + " Hz" : juce::String (v / 1000.0f, 2) + " kHz";
}
static juce::String db (float v, int) { return juce::String (v, 1) + " dB"; }
static juce::String panText (float v, int)
{
    const int p = juce::roundToInt (v * 100.0f);
    return p == 0 ? juce::String ("Mitte") : (p < 0 ? "L " + juce::String (-p) : "R " + juce::String (p));
}

// a kit that works as soon as the plug-in is opened (the "Erster Abdruck" preset starts from these)
struct VoiceDefault { float pitch, decay; int material, stamp; float level, pan; };
static const VoiceDefault voiceDefaults[numTracks] = {
    {   52.0f, 0.42f, matFelt,  stampRubber,  0.0f,  0.0f },   // 1 Filzschlag (kick)
    {  190.0f, 0.22f, matPaper, stampWood,   -1.0f,  0.0f },   // 2 Papier (snare / clap)
    {  560.0f, 0.12f, matWood,  stampWood,   -4.0f, -0.25f },  // 3 Holzblock
    { 3200.0f, 0.06f, matMetal, stampStone,  -9.0f,  0.2f },   // 4 Metall kurz (hat)
    { 2100.0f, 0.45f, matMetal, stampStone, -12.0f,  0.3f },   // 5 Metall lang (open hat)
    {  880.0f, 0.10f, matStone, stampStone,  -6.0f, -0.35f },  // 6 Kiesel
    {  140.0f, 0.30f, matWood,  stampRubber, -3.0f,  0.15f },  // 7 tiefes Holz (tom)
    { 4200.0f, 0.07f, matPaper, stampRubber, -9.0f, -0.15f },  // 8 Papierrascheln (shaker)
};

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto attrS = juce::AudioParameterFloatAttributes().withStringFromValueFunction (secs);
    auto attrP = juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct);
    auto attrH = juce::AudioParameterFloatAttributes().withStringFromValueFunction (hz);
    auto attrD = juce::AudioParameterFloatAttributes().withStringFromValueFunction (db);
    auto attrPan = juce::AudioParameterFloatAttributes().withStringFromValueFunction (panText);

    for (int t = 0; t < numTracks; ++t)
    {
        const auto& d = voiceDefaults[t];
        const juce::String n = juce::String (t + 1) + " ";
        auto id = [t] (const char* s) { return juce::ParameterID { tp (t, s), 1 }; };

        l.add (std::make_unique<APF> (id (tid::pitch), n + U ("Tonhöhe"), skewed (25.0f, 8000.0f, 400.0f), d.pitch, attrH));
        l.add (std::make_unique<APF> (id (tid::decay), n + "Abklingen", skewed (0.02f, 4.0f, 0.3f), d.decay, attrS));
        l.add (std::make_unique<APC> (id (tid::material), n + "Material", materialNames(), d.material));
        l.add (std::make_unique<APC> (id (tid::stamp), n + "Stempel", stampNames(), d.stamp));
        l.add (std::make_unique<APF> (id (tid::level), n + U ("Lautstärke"), NR (-40.0f, 6.0f, 0.1f), d.level, attrD));
        l.add (std::make_unique<APF> (id (tid::pan), n + "Panorama", NR (-1.0f, 1.0f), d.pan, attrPan));
        l.add (std::make_unique<APC> (id (tid::out), n + "Ausgang", juce::StringArray { "Summe", "einzeln" }, 0));

        l.add (std::make_unique<API> (id (tid::length), n + U ("Länge"), 1, numSteps, numSteps));
        l.add (std::make_unique<APF> (id (tid::ink), n + "Farbmenge", NR (0.1f, 1.0f), 1.0f, attrP));
        l.add (std::make_unique<APF> (id (tid::wear), n + "Abnutzung", skewed (0.0f, 0.5f, 0.1f), 0.08f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) {
                return juce::String (v * 100.0f, 1) + " % / Durchlauf"; })));
        l.add (std::make_unique<APC> (id (tid::mode), n + "Nachstempeln", modeNames(), modeEvery));
        l.add (std::make_unique<API> (id (tid::every), n + "Takte", 1, 32, 8));
        l.add (std::make_unique<APB> (id (tid::mute), n + "Stumm", false));
    }

    l.add (std::make_unique<APF> (juce::ParameterID { pid::fadeVol, 1 }, U ("Verblassen: Lautstärke"), NR (0.0f, 1.0f), 0.8f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::fadeTone, 1 }, "Verblassen: Helligkeit", NR (0.0f, 1.0f), 0.7f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::fadeDrop, 1 }, "Verblassen: Aussetzer", NR (0.0f, 1.0f), 0.5f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::fadeSmear, 1 }, "Verblassen: Verwischen", NR (0.0f, 1.0f), 0.3f, attrP));

    l.add (std::make_unique<APF> (juce::ParameterID { pid::swing, 1 }, "Swing", NR (0.0f, 1.0f), 0.0f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::drive, 1 }, U ("Sättigung"), NR (0.0f, 1.0f), 0.2f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::comp, 1 }, "Kompressor", NR (0.0f, 1.0f), 0.3f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::room, 1 }, "Raum", NR (0.0f, 1.0f), 0.15f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::gain, 1 }, "Pegel", NR (-36.0f, 6.0f, 0.1f), -3.0f, attrD));

    l.add (std::make_unique<APF> (juce::ParameterID { pid::tempo, 1 }, "Tempo (Standalone)", NR (50.0f, 200.0f, 0.1f), 112.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " BPM"; })));
    l.add (std::make_unique<APB> (juce::ParameterID { pid::run, 1 }, "Lauf (Standalone)", false));
    return l;
}
}
