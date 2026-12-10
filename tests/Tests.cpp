// STEMPEL offline tests: every material and stamp, every preset, fading and restamping, restamp modes,
// MIDI map, pattern switching, single outputs, polymeter, loops, state round trip, CPU, GUI snapshots.
//   StempelTests <outDir> [quick]     (run under xvfb-run for the snapshots)
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <iostream>
#include <chrono>

using namespace juce;

static int failures = 0;
#define CHECK(cond, msg) do { if (! (cond)) { ++failures; std::cout << "  FAIL: " << msg << "\n"; } } while (0)

static constexpr double SR = 48000.0;
static constexpr int BS = 256;

struct TestHead : AudioPlayHead
{
    double ppq = 0.0, bpm = 120.0;
    bool playing = true;
    Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setPpqPosition (ppq); p.setBpm (bpm); p.setIsPlaying (playing);
        p.setTimeSignature (AudioPlayHead::TimeSignature { 4, 4 });
        return p;
    }
};

static void setParam (st::Processor& p, const String& id, float v)
{
    if (auto* q = p.apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v));
}

struct Rig
{
    st::Processor p;
    TestHead head;
    AudioBuffer<float> buf;
    Rig()
    {
        p.enableAllBuses();                       // (setPlayConfigDetails would switch the single outputs off)
        p.setRateAndBufferSizeDetails (SR, BS);
        p.setPlayHead (&head);
        p.prepareToPlay (SR, BS);
        buf.setSize (p.getTotalNumOutputChannels(), BS);
    }
    // one block; returns sum of squares on the main bus (L+R)
    double block (MidiBuffer& m, bool& bad, float& peak, double* auxEnergy = nullptr, AudioBuffer<float>* capture = nullptr, int captureAt = 0)
    {
        p.processBlock (buf, m);
        double e = 0;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < BS; ++i)
            {
                const float v = buf.getSample (ch, i);
                if (! std::isfinite (v)) { bad = true; continue; }
                peak = std::max (peak, std::abs (v)); e += (double) v * v;
            }
        if (auxEnergy) for (int ch = 2; ch < buf.getNumChannels(); ++ch) { const auto* d = buf.getReadPointer (ch); for (int i = 0; i < BS; ++i) auxEnergy[(ch - 2) / 2] += (double) d[i] * d[i]; }
        if (capture && captureAt + BS <= capture->getNumSamples()) for (int ch = 0; ch < 2; ++ch) capture->copyFrom (ch, captureAt, buf, ch, 0, BS);
        if (head.playing) head.ppq += BS * head.bpm / 60.0 / SR;
        return e;
    }
    // play n bars; per-bar RMS of the main bus
    std::vector<double> bars (int n, bool& bad, float& peak, AudioBuffer<float>* capture = nullptr, double* aux = nullptr,
                              std::function<void (int, MidiBuffer&)> perBlock = {})
    {
        const double samplesPerBar = 4.0 * 60.0 / head.bpm * SR;
        const int blocks = (int) std::ceil (n * samplesPerBar / BS);
        if (capture) capture->setSize (2, blocks * BS);
        std::vector<double> acc ((size_t) n + 1, 0.0), cnt ((size_t) n + 1, 0.0);
        const double ppqStart = head.ppq;
        for (int b = 0; b < blocks; ++b)
        {
            MidiBuffer m;
            if (perBlock) perBlock (b, m);
            const int bar = juce::jlimit (0, n, (int) ((head.ppq - ppqStart) / 4.0));
            acc[(size_t) bar] += block (m, bad, peak, aux, capture, b * BS);
            cnt[(size_t) bar] += 2 * BS;
        }
        std::vector<double> r;
        for (int i = 0; i < n; ++i) r.push_back (std::sqrt (acc[(size_t) i] / std::max (1.0, cnt[(size_t) i])));
        return r;
    }
};

static void writeWav (const AudioBuffer<float>& b, const File& f)
{
    f.deleteFile();
    WavAudioFormat wav;
    std::unique_ptr<OutputStream> os (f.createOutputStream());
    if (! os) return;
    auto opts = AudioFormatWriterOptions().withSampleRate (SR).withNumChannels (b.getNumChannels()).withBitsPerSample (24);
    if (auto w = wav.createWriterFor (os, opts))
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

static void snapshot (Component& c, const File& f)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    f.deleteFile();
    PNGImageFormat png;
    if (auto os = f.createOutputStream()) png.writeImageToStream (img, *os);
}

static void onlyTrack (st::Processor& p, int keep)
{
    for (int t = 0; t < st::numTracks; ++t) setParam (p, st::tp (t, st::tid::mute), t == keep ? 0.0f : 1.0f);
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    const File out (argc > 1 ? File::getCurrentWorkingDirectory().getChildFile (argv[1]) : File::getCurrentWorkingDirectory().getChildFile ("test-out"));
    const bool quick = argc > 2 && String (argv[2]) == "quick";
    out.createDirectory();

    // ------------------------------------------------------------------ 1. voices: material x stamp
    std::cout << "== voices (material x stamp, 200 Hz, 0.3 s)\n";
    {
        for (int m = 0; m < st::numMaterials; ++m)
        {
            std::cout << "  " << st::materialNames()[m].paddedRight (' ', 7) << ":";
            for (int s = 0; s < 3; ++s)
            {
                st::Voice v; v.prepare (SR);
                st::HitSettings h; h.pitch = 200; h.decay = 0.3f; h.material = m; h.stamp = s; h.vel = 1.0f; h.amp = 1.0f;
                v.trigger (h, 7);
                std::vector<float> x ((size_t) SR, 0.0f);
                for (size_t o = 0; o < x.size(); o += BS) v.render (x.data() + o, (int) std::min ((size_t) BS, x.size() - o));
                float pk = 0; int zc = 0; bool bad = false;
                for (size_t i = 0; i < x.size(); ++i) { if (! std::isfinite (x[i])) bad = true; pk = std::max (pk, std::abs (x[i])); if (i && (x[i] > 0) != (x[i - 1] > 0)) ++zc; }
                std::cout << "  " << st::stampNames()[s].substring (0, 4) << " pk " << String (pk, 2) << " zc " << zc;
                CHECK (! bad, "voice not finite");
                CHECK (pk > 0.03f && pk < 4.0f, "voice level " << m << "/" << s << " = " << pk);
                CHECK (! v.isActive() || m == st::matMetal, "voice should have ended " << m << "/" << s);
            }
            std::cout << "\n";
        }
        // a pale print is duller: less energy in the highs (first difference) relative to the whole
        for (int m = 0; m < st::numMaterials; ++m)
        {
            double bright[2] = {};
            for (int k = 0; k < 2; ++k)
            {
                st::Voice v; v.prepare (SR);
                st::HitSettings h; h.pitch = 300; h.decay = 0.25f; h.material = m; h.stamp = st::stampStone; h.dull = k == 0 ? 0.0f : 1.0f;
                v.trigger (h, 3);
                std::vector<float> x ((size_t) (SR * 0.3), 0.0f);
                v.render (x.data(), (int) x.size());
                double e = 1e-12, d = 0;
                for (size_t i = 1; i < x.size(); ++i) { e += (double) x[i] * x[i]; d += (double) (x[i] - x[i - 1]) * (x[i] - x[i - 1]); }
                bright[k] = d / e;
            }
            CHECK (bright[1] < bright[0] * (m == st::matFelt ? 0.85 : 0.7), "dull not duller for material " << m << " (" << bright[0] << " -> " << bright[1] << ")");
        }
    }

    // ------------------------------------------------------------------ 2. every preset
    std::cout << "== presets (16 bars at 120 BPM)\n";
    {
        const int n = (int) st::factoryPresets().size();
        for (int i = 0; i < n; ++i)
        {
            Rig r;
            r.p.loadFactoryPreset (i);
            bool bad = false; float peak = 0;
            AudioBuffer<float> cap;
            const auto t0 = std::chrono::steady_clock::now();
            auto rms = r.bars (quick ? 8 : 16, bad, peak, &cap);
            const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            const double rtf = secs / (rms.size() * 2.0);
            String line = "  " + r.p.getProgramName (i).paddedRight (' ', 20) + " peak " + String (peak, 2) + "  rtf " + String (rtf, 3) + "  rms/bar:";
            for (auto v : rms) line << " " << String (Decibels::gainToDecibels (v, -99.0), 0);
            std::cout << line << "\n";
            CHECK (! bad, "preset " << i << " not finite");
            CHECK (peak < 1.0f, "preset " << i << " peak " << peak);
            CHECK (rms[0] > 0.01, "preset " << i << " too quiet");
            if (! quick) writeWav (cap, out.getChildFile ("preset_" + String (i).paddedLeft ('0', 2) + "_" + File::createLegalFileName (r.p.getProgramName (i)).replace (" ", "_") + ".wav"));
        }
    }

    // ------------------------------------------------------------------ 3. fading by hand, restamp
    std::cout << "== fading (von Hand) and restamp\n";
    {
        Rig r;
        r.p.loadFactoryPreset (4);   // Verblasster Druck: only by hand
        bool bad = false; float peak = 0;
        auto rms = r.bars (12, bad, peak);
        std::cout << "  bar 1 " << Decibels::gainToDecibels (rms[0]) << " dB, bar 12 " << Decibels::gainToDecibels (rms[11]) << " dB, ink t1 "
                  << r.p.view[0].ink.load() << "\n";
        CHECK (rms[11] < rms[0] * 0.6, "no fading by hand");
        CHECK (r.p.view[0].ink.load() < 0.35f, "ink did not run low");
        r.p.restampAll();
        auto after = r.bars (1, bad, peak);
        std::cout << "  after restamp " << Decibels::gainToDecibels (after[0]) << " dB, ink t1 " << r.p.view[0].ink.load() << "\n";
        CHECK (after[0] > rms[11] * 1.6, "restamp did not bring it back");
        CHECK (! bad, "fading not finite");
    }

    // ------------------------------------------------------------------ 4. restamp modes
    std::cout << "== restamp modes\n";
    {
        // alle n Takte (n = 4): ink drops, then jumps back at bar 4, 8, ...
        Rig r;
        r.p.loadFactoryPreset (0);
        for (int t = 0; t < st::numTracks; ++t) { setParam (r.p, st::tp (t, st::tid::mode), st::modeEvery); setParam (r.p, st::tp (t, st::tid::every), 4); setParam (r.p, st::tp (t, st::tid::wear), 0.1f); }
        bool bad = false; float peak = 0;
        std::vector<float> inkAtBarEnd;
        r.bars (9, bad, peak, nullptr, nullptr, [&] (int b, MidiBuffer&)
        {
            const double spb = 4.0 * 60.0 / 120.0 * SR / BS;
            if ((int) std::fmod ((double) b, spb) == (int) spb - 2) inkAtBarEnd.push_back (r.p.view[0].ink.load());
        });
        String s; for (auto v : inkAtBarEnd) s << String (v, 2) << " ";
        std::cout << "  alle 4 Takte, ink at bar ends: " << s << "\n";
        CHECK (inkAtBarEnd.size() >= 8 && inkAtBarEnd[3] < inkAtBarEnd[4] && inkAtBarEnd[2] > inkAtBarEnd[3], "every-n restamp wrong");

        // wenn leer: ink never stays at 0
        Rig e;
        e.p.loadFactoryPreset (5);   // Letzte Farbe
        float minInk = 1.0f, maxLate = 0.0f;
        e.bars (12, bad, peak, nullptr, nullptr, [&] (int b, MidiBuffer&) { minInk = std::min (minInk, e.p.view[0].ink.load()); if (b > 300) maxLate = std::max (maxLate, e.p.view[0].ink.load()); });
        std::cout << "  wenn leer: min ink " << minInk << ", max ink late " << maxLate << "\n";
        CHECK (maxLate > 0.8f, "empty-mode did not restamp");

        // Zufall: some restamps happen
        Rig z;
        z.p.loadFactoryPreset (6);
        const int before = z.p.view[2].restamps.load();
        z.bars (16, bad, peak);
        std::cout << "  Zufall: restamps on track 3 in 16 bars: " << z.p.view[2].restamps.load() - before << "\n";
        CHECK (z.p.view[2].restamps.load() - before >= 3, "random mode never restamps");
        CHECK (! bad, "modes not finite");
    }

    // ------------------------------------------------------------------ 5. MIDI map
    std::cout << "== MIDI\n";
    {
        Rig r;
        r.head.playing = false;
        bool bad = false; float peak = 0;
        double e = 0;
        for (int b = 0; b < 100; ++b)
        {
            MidiBuffer m;
            if (b == 2) m.addEvent (MidiMessage::noteOn (1, 36, 0.9f), 17);
            e += r.block (m, bad, peak);
        }
        std::cout << "  note 36 while stopped: energy " << e << "\n";
        CHECK (e > 1.0, "MIDI note does not play the voice");

        // restamp note
        r.head.playing = true; r.head.ppq = 0;
        for (int t = 0; t < 8; ++t) setParam (r.p, st::tp (t, st::tid::mode), st::modeHand);
        r.bars (6, bad, peak);
        const float low = r.p.view[0].ink.load();
        MidiBuffer m; m.addEvent (MidiMessage::noteOn (1, 48, 1.0f), 0);
        r.block (m, bad, peak);
        std::cout << "  note 48: ink " << low << " -> " << r.p.view[0].ink.load() << "\n";
        CHECK (r.p.view[0].ink.load() > low + 0.2f, "restamp note");

        // pattern switch at the next bar
        r.p.copyPattern (0, 2);
        r.p.setStep (2, 0, 1, 2);
        MidiBuffer pm; pm.addEvent (MidiMessage::noteOn (1, 62, 1.0f), 0);
        const double barAt = r.head.ppq;
        r.block (pm, bad, peak);
        CHECK (r.p.getActivePattern() == 0 || std::fmod (barAt, 4.0) < 0.05, "pattern switched before the bar");
        while (std::floor (r.head.ppq / 4.0) == std::floor (barAt / 4.0)) { MidiBuffer x; r.block (x, bad, peak); }
        MidiBuffer x; r.block (x, bad, peak);
        std::cout << "  pattern after the bar: " << r.p.getActivePattern() + 1 << "\n";
        CHECK (r.p.getActivePattern() == 2, "pattern did not switch");
        MidiBuffer pc; pc.addEvent (MidiMessage::programChange (1, 5), 0);
        r.block (pc, bad, peak);
        CHECK (r.p.getRequestedPattern() == 5, "program change");
    }

    // ------------------------------------------------------------------ 6. single outputs
    std::cout << "== single outputs\n";
    {
        Rig r;
        r.p.loadFactoryPreset (0);
        onlyTrack (r.p, 1);
        setParam (r.p, st::tp (1, st::tid::out), st::outSingle);
        setParam (r.p, st::pid::room, 0.0f);
        bool bad = false; float peak = 0;
        double aux[st::numTracks] = {};
        auto rms = r.bars (2, bad, peak, nullptr, aux);
        std::cout << "  main rms " << rms[0] << ", aux 2 energy " << aux[1] << ", aux 1 energy " << aux[0] << "\n";
        CHECK (rms[0] < 1.0e-4 && aux[1] > 1.0 && aux[0] < 1.0e-6, "voice 2 not on its own output");
    }

    // ------------------------------------------------------------------ 7. polymeter, loops, swing
    std::cout << "== polymeter / loop / swing\n";
    {
        Rig r;
        r.p.loadFactoryPreset (8);   // Polymeter-Siegel
        bool bad = false; float peak = 0;
        int maxPos[st::numTracks] = {};
        r.bars (4, bad, peak, nullptr, nullptr, [&] (int, MidiBuffer&) { for (int t = 0; t < 8; ++t) maxPos[t] = std::max (maxPos[t], r.p.view[(size_t) t].pos.load()); });
        String s; for (int t = 0; t < 8; ++t) s << maxPos[t] + 1 << " ";
        std::cout << "  lengths seen: " << s << "\n";
        CHECK (maxPos[5] == 4 && maxPos[3] == 6 && maxPos[0] == 15, "polymeter lengths");

        // a loop: jump back to 0 every 2 bars; hits must continue
        Rig l;
        l.p.loadFactoryPreset (0);
        int hits0 = l.p.view[0].hits.load();
        for (int b = 0; b < 2000; ++b)
        {
            MidiBuffer m; l.block (m, bad, peak);
            if (l.head.ppq >= 8.0) l.head.ppq -= 8.0;
        }
        const int hits = l.p.view[0].hits.load() - hits0;
        std::cout << "  looped kick hits in " << String (2000.0 * BS / SR, 1) << " s: " << hits << "\n";
        CHECK (hits > 15, "loop stops the sequencer");

        // swing: even steps unchanged, odd steps later. Measure where the hat (every 8th) sounds
        Rig w;
        w.p.loadFactoryPreset (0);
        onlyTrack (w.p, 3);
        setParam (w.p, st::pid::swing, 1.0f); setParam (w.p, st::pid::room, 0.0f); setParam (w.p, st::pid::fadeSmear, 0.0f);
        for (int k = 0; k < 16; ++k) w.p.setStep (0, 3, k, (juce::uint8) (k == 1 ? 2 : 0));
        AudioBuffer<float> cap;
        w.bars (1, bad, peak, &cap);
        int onset = -1;
        for (int i = 0; i < cap.getNumSamples(); ++i) if (std::abs (cap.getSample (0, i)) > 0.01f) { onset = i; break; }
        const double expect = (1.0 + 0.5) * 0.25 * 60.0 / 120.0 * SR;
        std::cout << "  swung step 2 at sample " << onset << " (expected about " << (int) expect << ")\n";
        CHECK (std::abs (onset - expect) < 300, "swing timing");
        CHECK (! bad, "poly/loop not finite");
    }

    // ------------------------------------------------------------------ 8. state round trip
    std::cout << "== state\n";
    {
        Rig a;
        a.p.loadFactoryPreset (2);
        a.p.setStep (3, 5, 7, 2);
        a.p.requestPattern (3);
        setParam (a.p, st::tp (4, st::tid::pitch), 777.0f);
        a.p.keepPatterns = true;
        MemoryBlock mb; a.p.getStateInformation (mb);
        Rig b;
        b.p.setStateInformation (mb.getData(), (int) mb.getSize());
        bool same = true;
        for (int i = 0; i < st::numPatterns; ++i) same &= a.p.patternToString (i) == b.p.patternToString (i);
        CHECK (same, "patterns not restored");
        CHECK (b.p.getRequestedPattern() == 3 && b.p.keepPatterns, "pattern slot / keep flag not restored");
        CHECK (std::abs (b.p.apvts.getRawParameterValue (st::tp (4, st::tid::pitch))->load() - 777.0f) < 1.0f, "params not restored");
        CHECK (b.p.getPresetName() == a.p.getPresetName(), "preset name");
        std::cout << "  " << mb.getSize() << " bytes\n";
        // keep patterns: a preset change leaves them
        b.p.loadFactoryPreset (9);
        CHECK (b.p.patternToString (3) == a.p.patternToString (3), "keepPatterns ignored");
    }

    // ------------------------------------------------------------------ 9. CPU worst case
    std::cout << "== CPU\n";
    {
        Rig r;
        r.p.loadFactoryPreset (14);   // Schmiede: long metal
        for (int t = 0; t < 8; ++t) { for (int s = 0; s < 16; ++s) r.p.setStep (0, t, s, 2); setParam (r.p, st::tp (t, st::tid::decay), 4.0f); }
        r.head.bpm = 180;
        bool bad = false; float peak = 0;
        const auto t0 = std::chrono::steady_clock::now();
        r.bars (8, bad, peak);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        const double rtf = secs / (8 * 4 * 60.0 / 180.0);
        std::cout << "  all 8 voices on every 16th, 4 s decay: rtf " << rtf << ", peak " << peak << "\n";
        CHECK (rtf < 0.25, "too slow");
        CHECK (! bad && peak < 1.0f, "worst case not finite / too loud");
    }

    // ------------------------------------------------------------------ 10. GUI snapshots
    std::cout << "== GUI\n";
    {
        Rig r;
        r.p.loadFactoryPreset (0);
        bool bad = false; float peak = 0;
        std::unique_ptr<st::Editor> ed (dynamic_cast<st::Editor*> (r.p.createEditor()));
        CHECK (ed != nullptr, "no editor");
        if (ed)
        {
            r.bars (1, bad, peak);
            ed->refreshNow(); ed->refreshNow();
            snapshot (*ed, out.getChildFile ("gui_fresh.png"));
            r.bars (6, bad, peak);
            r.head.ppq += 0.25 * 5;   // stop mid-bar, playhead visible
            MidiBuffer m; r.block (m, bad, peak);
            ed->selectTrack (1);
            ed->refreshNow(); ed->refreshNow();
            snapshot (*ed, out.getChildFile ("gui_faded.png"));
            r.p.loadFactoryPreset (8);
            ed->selectTrack (5);
            r.bars (5, bad, peak);
            ed->refreshNow(); ed->refreshNow();
            snapshot (*ed, out.getChildFile ("gui_polymeter.png"));
            std::cout << "  snapshots written\n";
        }
        ed.reset();
    }

    std::cout << (failures == 0 ? "ALL TESTS PASSED\n" : String (failures) + " FAILURES\n");
    return failures == 0 ? 0 : 1;
}
