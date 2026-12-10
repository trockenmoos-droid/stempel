// STEMPEL — drum machine by trockenmoos: beats printed like a seal (rakkan) that slowly runs out of ink
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include "Params.h"
#include "Voice.h"

namespace st
{
struct FactoryPreset
{
    juce::String name, category;
    std::vector<std::pair<juce::String, float>> values;   // real (unnormalised) values; choices/bools as index
    // up to 8 patterns, each 8 rows of up to 16 chars: '.' off, 'x' print, 'X' accent
    std::vector<std::array<const char*, numTracks>> patterns;
};
const std::vector<FactoryPreset>& factoryPresets();

// 0 = off, 1 = print, 2 = accent
using StepGrid = std::array<std::array<std::atomic<juce::uint8>, numSteps>, numTracks>;

class Processor : public juce::AudioProcessor
{
public:
    Processor();
    ~Processor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "STEMPEL"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return (int) factoryPresets().size(); }
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int index) override { loadFactoryPreset (index); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- patterns (edited by the GUI, read by the audio thread) -----------------
    juce::uint8 getStep (int pattern, int track, int step) const { return patterns[(size_t) pattern][(size_t) track][(size_t) step].load(); }
    void setStep (int pattern, int track, int step, juce::uint8 v);
    void clearPattern (int pattern);
    void copyPattern (int from, int to);
    int getActivePattern() const { return activePattern.load(); }
    int getRequestedPattern() const { return requestedPattern.load(); }
    void requestPattern (int p);              // switches at the next bar while playing, at once when stopped
    juce::String patternToString (int pattern) const;
    void patternFromString (int pattern, const juce::String& s);

    // ---- stamping ---------------------------------------------------------------
    void restamp (int track) { restampRequests.fetch_or (1u << track); }
    void restampAll() { restampRequests.fetch_or (0xffu); }
    void audition (int track) { auditionRequests.fetch_or (1u << track); }

    // ---- presets ----------------------------------------------------------------
    void loadFactoryPreset (int index);
    juce::String getPresetName() const { return presetName; }
    std::atomic<int> presetVersion { 0 };
    bool keepPatterns = false;     // presets change only the sound, not the patterns

    // ---- for the interface ------------------------------------------------------
    struct TrackView
    {
        std::atomic<float> ink { 1.0f };          // ink left on the stamp
        std::atomic<int> pos { -1 };              // current step (-1 = stopped)
        std::atomic<int> restamps { 0 };          // counts re-inkings (for the flash)
        std::atomic<int> hits { 0 };              // counts prints
        std::array<std::atomic<float>, numSteps> printed;   // ink of the last print on each step
        std::array<std::atomic<bool>, numSteps> dropped;    // last print fell out
        TrackView() { for (auto& p : printed) p = 1.0f; for (auto& d : dropped) d = false; }
    };
    std::array<TrackView, numTracks> view;
    std::atomic<bool> playing { false };
    std::atomic<int> barCount { 0 };
    bool isStandalone() const { return wrapperType == wrapperType_Standalone; }

    juce::AudioProcessorValueTreeState apvts;

private:
    struct TrackParams
    {
        float pitch, decay, level, pan, ink, wear;
        int material, stamp, out, length, mode, every;
        bool mute;
    };
    struct PendingHit { int delay; int track; float vel, ink; bool fromSequencer; };
    struct Event { int offset; int track; float vel, ink; };

    static BusesProperties makeBuses();
    void readTrackParams();
    void doRestamp (int track, bool fresh);
    void sequenceStep (juce::int64 step, int offset, int stepsPerBar, juce::Array<Event>& events, int blockSize);
    void startHit (const Event& e);
    void updatePrintedForRestamp (int track);
    void showFreshInk();

    std::array<StepGrid, numPatterns> patterns;
    std::atomic<int> activePattern { 0 }, requestedPattern { 0 };
    std::atomic<juce::uint32> restampRequests { 0 }, auditionRequests { 0 };
    std::atomic<bool> freshRequest { false };

    std::array<juce::AudioParameterFloat*, numTracks> pPitch {}, pDecay {}, pLevel {}, pPan {}, pInk {}, pWear {};
    std::array<juce::AudioParameterChoice*, numTracks> pMaterial {}, pStamp {}, pOut {}, pMode {};
    std::array<juce::AudioParameterInt*, numTracks> pLength {}, pEvery {};
    std::array<juce::AudioParameterBool*, numTracks> pMute {};
    std::array<TrackParams, numTracks> trk {};

    std::array<Voice, numTracks> voices;
    std::array<float, numTracks> ink {};
    std::vector<PendingHit> pending;
    juce::AudioBuffer<float> voiceBuf;
    juce::Array<Event> events;
    juce::Random rand { 0x5eed };
    juce::uint32 hitSeed = 1;

    double sampleRate = 48000.0;
    bool wasPlaying = false;
    double internalPpq = 0.0;
    juce::int64 lastStepDone = std::numeric_limits<juce::int64>::min();
    double lastPpqEnd = -1.0;

    // bus
    juce::dsp::Reverb reverb;
    float compEnv = 0.0f;
    juce::SmoothedValue<float> gainSm, driveSm;
    std::array<juce::SmoothedValue<float>, numTracks> levelSm, panSm;

    juce::String presetName { "Init" };
    int currentPreset = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Processor)
};
}
