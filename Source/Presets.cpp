// STEMPEL — factory presets by trockenmoos
#include "PluginProcessor.h"

namespace st
{
namespace
{
using Values = std::vector<std::pair<juce::String, float>>;

struct V { float pitch, decay; int mat, stamp; float level, pan; };
struct T { int len; float ink, wear; int mode, every; };

// a whole kit (8 voices) + 8 tracks + globals
Values kit (std::initializer_list<V> voices, std::initializer_list<T> tracks, Values globals)
{
    Values v;
    int t = 0;
    for (const auto& x : voices)
    {
        v.push_back ({ tp (t, tid::pitch), x.pitch });  v.push_back ({ tp (t, tid::decay), x.decay });
        v.push_back ({ tp (t, tid::material), (float) x.mat }); v.push_back ({ tp (t, tid::stamp), (float) x.stamp });
        v.push_back ({ tp (t, tid::level), x.level }); v.push_back ({ tp (t, tid::pan), x.pan });
        ++t;
    }
    t = 0;
    for (const auto& x : tracks)
    {
        v.push_back ({ tp (t, tid::length), (float) x.len }); v.push_back ({ tp (t, tid::ink), x.ink });
        v.push_back ({ tp (t, tid::wear), x.wear }); v.push_back ({ tp (t, tid::mode), (float) x.mode });
        v.push_back ({ tp (t, tid::every), (float) x.every });
        ++t;
    }
    for (auto& g : globals) v.push_back (g);
    return v;
}

// the default kit (same as the parameter defaults)
const std::initializer_list<V> baseKit {
    {   52, 0.42f, matFelt,  stampRubber,   0,  0.0f },
    {  190, 0.22f, matPaper, stampWood,    -1,  0.0f },
    {  560, 0.12f, matWood,  stampWood,    -4, -0.25f },
    { 3200, 0.06f, matMetal, stampStone,   -9,  0.2f },
    { 2100, 0.45f, matMetal, stampStone,  -12,  0.3f },
    {  880, 0.10f, matStone, stampStone,   -6, -0.35f },
    {  140, 0.30f, matWood,  stampRubber,  -3,  0.15f },
    { 4200, 0.07f, matPaper, stampRubber,  -9, -0.15f },
};
T every (int n, float wear = 0.08f, int len = 16, float ink = 1.0f) { return { len, ink, wear, modeEvery, n }; }
T hand (float wear = 0.08f, int len = 16, float ink = 1.0f) { return { len, ink, wear, modeHand, 8 }; }
T chance (int n, float wear = 0.08f, int len = 16, float ink = 1.0f) { return { len, ink, wear, modeRandom, n }; }
T empty (float wear = 0.08f, int len = 16, float ink = 1.0f) { return { len, ink, wear, modeEmpty, 8 }; }
}

const std::vector<FactoryPreset>& factoryPresets()
{
    using namespace pid;
    static const std::vector<FactoryPreset> presets {
        // ================================================================ Gestempelt
        { "Erster Abdruck", "Gestempelt",
          kit (baseKit, { every (8), every (8), every (8), every (8, 0.1f), every (8), every (8), every (8), every (8, 0.12f) }, {}),
          { { "X.....x...X.....", "....X.......X...", "..x.......x...x.", "x.x.x.x.x.x.x.x.", "...............x",
              "...x.....x......", ".............x..", "x.xxx.xxx.xxx.xx" },
            { "X.....x...X..x..", "....X.......X..x", "..x...x...x...x.", "x.x.x.x.x.x.x.x.", "......x.......x.",
              "...x..x..x......", "...........x.x.x", "x.xxx.xxx.xxx.xx" },
            { "X.......X.......", "........X.......", "................", "..x...x...x...x.", "................",
              "................", "................", "x...x...x...x..." } } },

        { "Rakkan", "Gestempelt",
          kit ({ {   46, 0.55f, matFelt,  stampRubber,   0,  0.0f },
                 {  260, 0.18f, matWood,  stampWood,    -3,  0.0f },
                 {  720, 0.09f, matWood,  stampStone,   -7, -0.3f },
                 { 5200, 0.05f, matMetal, stampStone,  -13,  0.25f },
                 { 1500, 1.20f, matMetal, stampWood,   -16, -0.2f },
                 {  420, 0.20f, matStone, stampWood,    -8,  0.35f },
                 {  110, 0.40f, matWood,  stampRubber,  -5,  0.1f },
                 { 2800, 0.12f, matPaper, stampRubber, -11, -0.1f } },
               { every (16, 0.05f), every (16, 0.05f), every (16, 0.06f), every (16, 0.07f), every (16, 0.04f), every (16, 0.06f),
                 every (16, 0.05f), every (16, 0.07f) },
               { { room, 0.3f }, { comp, 0.25f }, { drive, 0.1f } }),
          { { "X.........x.....", "........X.......", "......x.......x.", "..x...x...x...x.", "X...............",
              "...x.........x..", "..............x.", "....x.......x..." } } },

        { "Druckerei", "Gestempelt",
          kit ({ {   55, 0.35f, matFelt,  stampWood,     0,  0.0f },
                 {  210, 0.16f, matPaper, stampStone,   -2,  0.0f },
                 {  620, 0.08f, matWood,  stampStone,   -6,  0.2f },
                 { 3800, 0.04f, matMetal, stampStone,   -8, -0.2f },
                 { 2400, 0.30f, matMetal, stampStone,  -11,  0.25f },
                 {  950, 0.07f, matStone, stampStone,   -8, -0.4f },
                 {  170, 0.22f, matWood,  stampRubber,  -5,  0.3f },
                 { 5000, 0.05f, matPaper, stampStone,  -10,  0.1f } },
               { every (4, 0.05f), every (4, 0.06f), every (4), every (4, 0.1f), every (4), every (4), every (4), every (4, 0.1f) },
               { { comp, 0.55f }, { drive, 0.35f }, { room, 0.08f }, { gain, -4.0f } }),
          { { "X...X...X...X...", "....X.......X...", "..x...x...x..x..", "xxXxxxXxxxXxxxXx", "..x...x...x...x.",
              ".x...x.x...x...x", "...........x..x.", "x.x.x.x.x.x.x.x." },
            { "X...X...X...X.x.", "....X..x....X...", "..x.x.x...x.x.x.", "xxXxxxXxxxXxxxXx", "..x...x...x.x.x.",
              ".x.x.x.x.x.x.x.x", ".......x...x..xx", "xxxxxxxxxxxxxxxx" } } },

        { "Tuschbeat", "Gestempelt",
          kit ({ {   58, 0.38f, matFelt,  stampRubber,   0,  0.0f },
                 {  175, 0.26f, matPaper, stampWood,    -1,  0.05f },
                 {  480, 0.14f, matWood,  stampWood,    -5, -0.3f },
                 { 3000, 0.07f, matMetal, stampWood,    -9,  0.3f },
                 { 1900, 0.60f, matMetal, stampWood,   -14,  0.35f },
                 {  760, 0.11f, matStone, stampRubber,  -7, -0.4f },
                 {  120, 0.35f, matWood,  stampRubber,  -4,  0.2f },
                 { 3600, 0.09f, matPaper, stampRubber,  -9, -0.2f } },
               { every (8), every (8), every (8), every (8), every (8), every (8), every (8), every (8) },
               { { swing, 0.45f }, { comp, 0.4f }, { room, 0.2f }, { fadeSmear, 0.45f } }),
          { { "X.....x...x.....", "....X.......X..x", "..x.....x.....x.", "x.xxx.xxx.xxx.xx", "......x.......x.",
              ".x.......x......", "..........x..x..", "x.x.x.x.x.x.x.x." },
            { "X.....x...x..x..", "....X.......X...", "..x..x..x.....x.", "x.xxx.xxx.xxx.xx", "..............x.",
              ".x....x..x......", ".............xxx", "x.x.x.x.x.x.x.x." } } },

        // ================================================================ Verblassen
        { "Verblasster Druck", "Verblassen",
          kit (baseKit, { hand (0.07f), hand (0.07f), hand (0.07f), hand (0.08f), hand (0.07f), hand (0.07f), hand (0.07f), hand (0.09f) },
               { { fadeVol, 0.9f }, { fadeTone, 0.85f } }),
          { { "X.....x...X.....", "....X.......X...", "..x.......x...x.", "x.x.x.x.x.x.x.x.", "...............x",
              "...x.....x......", ".............x..", "x.xxx.xxx.xxx.xx" } } },

        { "Letzte Farbe", "Verblassen",
          kit (baseKit, { empty (0.22f), empty (0.25f), empty (0.3f), empty (0.28f), empty (0.3f), empty (0.3f), empty (0.25f), empty (0.35f) },
               { { fadeVol, 1.0f }, { fadeTone, 0.9f }, { fadeDrop, 0.7f }, { fadeSmear, 0.5f } }),
          { { "X.....x...X.....", "....X.......X...", "..x.......x...x.", "x.x.x.x.x.x.x.x.", "...............x",
              "...x.....x......", ".............x..", "x.xxx.xxx.xxx.xx" } } },

        { "Zufallsstempel", "Verblassen",
          kit (baseKit, { chance (4, 0.1f), chance (3, 0.12f), chance (2, 0.15f), chance (2, 0.15f), chance (5, 0.12f),
                          chance (3, 0.15f), chance (4, 0.12f), chance (2, 0.18f) },
               { { fadeDrop, 0.6f }, { room, 0.2f } }),
          { { "X.....x...X.....", "....X.......X...", "..x...x...x...x.", "x.x.x.x.x.x.x.x.", "......x.......x.",
              "...x..x..x....x.", ".............x.x", "xxxxxxxxxxxxxxxx" } } },

        { U ("Brüchig"), "Verblassen",
          kit (baseKit, { every (6, 0.07f, 16, 0.8f), every (6, 0.08f, 16, 0.75f), every (6, 0.08f, 16, 0.75f), every (6, 0.09f, 16, 0.75f),
                          every (6, 0.08f, 16, 0.7f), every (6, 0.08f, 16, 0.75f), every (6, 0.08f, 16, 0.75f), every (6, 0.1f, 16, 0.7f) },
               { { fadeDrop, 1.0f }, { fadeSmear, 0.7f }, { fadeTone, 0.6f }, { drive, 0.4f } }),
          { { "X..x..x...X..x..", "....X..x....X...", "..x.x.....x.x.x.", "xxxxxxxxxxxxxxxx", "......x.......x.",
              "...x.x...x.x....", ".........x...x..", "x.xxx.xxx.xxx.xx" } } },

        { "Polymeter-Siegel", "Verblassen",
          kit (baseKit, { every (8, 0.06f, 16), every (8, 0.08f, 12), every (8, 0.1f, 10), every (8, 0.08f, 7), every (8, 0.08f, 9),
                          every (8, 0.1f, 5), every (8, 0.08f, 11), every (8, 0.1f, 13) },
               { { room, 0.2f } }),
          { { "X.......x.......", "....X......x", "x..x..x...", "x.xx.x.", "....x...x",
              "x..x.", "..x....x..x", "x.xx.x.xx.x.x" } } },

        // ================================================================ Materialien
        { "Holzschnitt", "Materialien",
          kit ({ {   80, 0.30f, matWood, stampRubber,   0,  0.0f },
                 {  330, 0.12f, matWood, stampWood,    -3,  0.0f },
                 {  520, 0.10f, matWood, stampWood,    -5, -0.3f },
                 {  880, 0.07f, matWood, stampStone,   -7,  0.3f },
                 { 1320, 0.05f, matWood, stampStone,   -9, -0.4f },
                 {  660, 0.15f, matWood, stampRubber,  -6,  0.4f },
                 {  220, 0.20f, matWood, stampWood,    -4, -0.15f },
                 { 2600, 0.03f, matWood, stampStone,  -11,  0.15f } },
               { every (8), every (8), every (8), every (8), every (8), every (8), every (8), every (8) },
               { { room, 0.25f }, { swing, 0.2f } }),
          { { "X..x..x...X..x..", "....x.......x...", "..x...x..x....x.", ".x..x..x..x..x..", "x.....x.....x...",
              "...x.......x....", ".......x......x.", "x.x.x.x.x.x.x.x." } } },

        { "Steinbruch", "Materialien",
          kit ({ {   60, 0.30f, matStone, stampRubber,   0,  0.0f },
                 {  240, 0.14f, matStone, stampStone,   -3,  0.0f },
                 {  610, 0.10f, matStone, stampStone,   -6, -0.3f },
                 { 2900, 0.05f, matStone, stampStone,  -10,  0.3f },
                 { 1800, 0.25f, matStone, stampWood,   -12, -0.25f },
                 { 1100, 0.07f, matStone, stampStone,   -8,  0.4f },
                 {  150, 0.25f, matStone, stampWood,    -4, -0.1f },
                 { 4400, 0.04f, matStone, stampStone,  -12,  0.15f } },
               { every (6, 0.1f), every (6, 0.1f), every (6, 0.1f), every (6, 0.12f), every (6, 0.1f), every (6, 0.12f),
                 every (6, 0.1f), every (6, 0.12f) },
               { { drive, 0.35f }, { comp, 0.45f }, { room, 0.12f } }),
          { { "X.....X...X.....", "....X.......X...", "..x...x.x...x...", "x.x.x.x.x.x.x.x.", "..............x.",
              ".x..x..x..x..x..", "...........x..x.", "xxxxxxxxxxxxxxxx" } } },

        { "Papierwerkstatt", "Materialien",
          kit ({ {   70, 0.30f, matPaper, stampRubber,   0,  0.0f },
                 {  160, 0.30f, matPaper, stampWood,    -2,  0.0f },
                 {  420, 0.15f, matPaper, stampWood,    -5, -0.3f },
                 { 5500, 0.05f, matPaper, stampStone,   -9,  0.3f },
                 { 2500, 0.40f, matPaper, stampWood,   -10, -0.3f },
                 {  900, 0.08f, matPaper, stampStone,   -7,  0.4f },
                 {  280, 0.50f, matPaper, stampRubber,  -6, -0.1f },
                 { 3500, 0.10f, matPaper, stampRubber,  -9,  0.15f } },
               { every (8), every (8), every (8), every (8), every (8), every (8), every (8), every (8) },
               { { room, 0.22f }, { comp, 0.35f } }),
          { { "X.....x...X.....", "....X.......X...", "..x.x.....x.x...", "x.x.x.x.x.x.x.x.", "......x.......x.",
              "...x.....x....x.", "x...........x...", "xxxxxxxxxxxxxxxx" } } },

        { "Filzpantoffel", "Materialien",
          kit ({ {   45, 0.50f, matFelt, stampRubber,   0,  0.0f },
                 {  120, 0.25f, matFelt, stampRubber,  -2,  0.0f },
                 {  300, 0.15f, matFelt, stampRubber,  -4, -0.3f },
                 { 1500, 0.08f, matFelt, stampWood,    -6,  0.3f },
                 {  800, 0.20f, matFelt, stampRubber,  -7, -0.35f },
                 {  220, 0.18f, matFelt, stampWood,    -5,  0.35f },
                 {   90, 0.35f, matFelt, stampRubber,  -3,  0.1f },
                 { 2500, 0.06f, matPaper, stampRubber, -12, -0.1f } },
               { every (8), every (8), every (8), every (8), every (8), every (8), every (8), every (8) },
               { { room, 0.3f }, { fadeTone, 0.9f }, { drive, 0.15f } }),
          { { "X.....x...X.....", "....X.......X...", "..x...x...x...x.", ".x.x.x.x.x.x.x.x", "x.......x.......",
              "...x.....x...x..", "...........x..x.", "x.x.x.x.x.x.x.x." } } },

        { "Schmiede", "Materialien",
          kit ({ {   65, 0.40f, matFelt,  stampWood,     0,  0.0f },
                 {  320, 0.35f, matMetal, stampStone,   -6,  0.0f },
                 {  640, 0.25f, matMetal, stampWood,    -9, -0.3f },
                 { 4800, 0.05f, matMetal, stampStone,  -10,  0.3f },
                 { 2200, 0.90f, matMetal, stampStone,  -14, -0.3f },
                 { 1200, 0.15f, matMetal, stampStone,  -10,  0.4f },
                 {  180, 0.60f, matMetal, stampRubber, -10, -0.1f },
                 { 6500, 0.04f, matMetal, stampStone,  -13,  0.15f } },
               { every (8), every (8), every (8), every (8), every (8), every (8), every (8), every (8) },
               { { room, 0.2f }, { comp, 0.4f } }),
          { { "X.....x...X.....", "....X.......X...", "..x.....x.....x.", "x.x.x.x.x.x.x.x.", "X...............",
              "...x.....x...x..", ".............x..", "xxxxxxxxxxxxxxxx" } } },

        { "Moosboden", "Materialien",
          kit ({ {   48, 0.60f, matFelt,  stampRubber,   0,  0.0f },
                 {  140, 0.40f, matPaper, stampRubber,  -4,  0.0f },
                 {  380, 0.18f, matWood,  stampRubber,  -6, -0.3f },
                 { 2600, 0.10f, matPaper, stampWood,   -10,  0.3f },
                 {  950, 0.80f, matMetal, stampRubber, -18, -0.4f },
                 {  520, 0.12f, matStone, stampRubber,  -8,  0.4f },
                 {  100, 0.45f, matFelt,  stampRubber,  -5, -0.1f },
                 { 3200, 0.12f, matPaper, stampRubber, -11,  0.2f } },
               { every (12, 0.05f), every (12, 0.06f), every (12, 0.07f), every (12, 0.08f), every (12, 0.05f),
                 every (12, 0.07f), every (12, 0.06f), every (12, 0.08f) },
               { { room, 0.45f }, { fadeTone, 0.85f }, { swing, 0.3f }, { gain, -2.0f } }),
          { { "X.........x.....", "....x.......x...", "......x.......x.", "..x...x...x...x.", "x...............",
              ".x.......x......", "..........x.....", "x..x..x..x..x..x" } } },
    };
    return presets;
}
}
