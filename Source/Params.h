// STEMPEL — parameter IDs, layout and the MIDI map
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace st
{
// string literals with umlauts are UTF-8 in the source files
inline juce::String U (const char* utf8) { return juce::String::fromUTF8 (utf8); }

inline constexpr int numTracks = 8;
inline constexpr int numSteps = 16;
inline constexpr int numPatterns = 8;

// per-track parameters: id = "t" + (track 1..8) + "_" + suffix, e.g. "t3_pitch"
namespace tid
{
    // Stimme (the sound)
    inline constexpr auto pitch    = "pitch";     // Tonhöhe (Hz)
    inline constexpr auto decay    = "decay";     // Abklingen (s)
    inline constexpr auto material = "material";  // Holz / Stein / Papier / Filz / Metall
    inline constexpr auto stamp    = "stamp";     // Stempelmaterial: Holz / Stein / Gummi (the strike)
    inline constexpr auto level    = "level";     // Lautstärke (dB)
    inline constexpr auto pan      = "pan";       // Panorama
    inline constexpr auto out      = "out";       // Ausgang: Summe / einzeln
    // Spur (the sequencer track)
    inline constexpr auto length   = "len";       // Länge in Schritten (1..16)
    inline constexpr auto ink      = "ink";       // Farbmenge: how saturated a fresh stamp prints
    inline constexpr auto wear     = "wear";      // Abnutzung pro Durchlauf
    inline constexpr auto mode     = "mode";      // Nachstempeln: von Hand / alle n Takte / Zufall / wenn leer
    inline constexpr auto every    = "every";     // n Takte
    inline constexpr auto mute     = "mute";
}
inline juce::String tp (int track, const char* suffix) { return "t" + juce::String (track + 1) + "_" + suffix; }

namespace pid
{
    // Abnutzung: what a fading print does to the sound
    inline constexpr auto fadeVol   = "fadeVol";    // Lautstärke
    inline constexpr auto fadeTone  = "fadeTone";   // Helligkeit (dumpfer)
    inline constexpr auto fadeDrop  = "fadeDrop";   // Aussetzer (and brittle breaks inside a hit)
    inline constexpr auto fadeSmear = "fadeSmear";  // Verwischen (timing)
    // Takt & Bus
    inline constexpr auto swing  = "swing";
    inline constexpr auto drive  = "drive";        // Sättigung
    inline constexpr auto comp   = "comp";         // Kompressor
    inline constexpr auto room   = "room";         // Raum
    inline constexpr auto gain   = "gain";         // Pegel
    // only used without a host transport (Standalone)
    inline constexpr auto tempo  = "tempo";
    inline constexpr auto run    = "run";
}

enum Material { matWood = 0, matStone, matPaper, matFelt, matMetal, numMaterials };
enum StampMat { stampWood = 0, stampStone, stampRubber };
enum RestampMode { modeHand = 0, modeEvery, modeRandom, modeEmpty };
enum OutMode { outMain = 0, outSingle };

juce::StringArray materialNames();
juce::StringArray stampNames();
juce::StringArray modeNames();

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

// MIDI map (note numbers; Ableton names in brackets, C3 = 60)
namespace midimap
{
    inline constexpr int playFirst     = 36;  // 36..43 (C1..G1): play voice 1..8
    inline constexpr int restampFirst  = 48;  // 48..55 (C2..G2): restamp track 1..8
    inline constexpr int restampAll    = 56;  // 56 (G#2): restamp everything
    inline constexpr int patternFirst  = 60;  // 60..67 (C3..G3): pattern 1..8 (at the next bar)
    // Program Change 0..7 also selects pattern 1..8
}
}
