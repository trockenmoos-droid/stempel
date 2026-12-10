#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace st
{
juce::AudioProcessor::BusesProperties Processor::makeBuses()
{
    auto b = BusesProperties().withOutput ("Summe", juce::AudioChannelSet::stereo(), true);
    // single outputs: one stereo bus per voice (a voice set to "einzeln" plays there, dry, without the bus effects)
    for (int t = 0; t < numTracks; ++t)
        b = b.withOutput ("Stimme " + juce::String (t + 1), juce::AudioChannelSet::stereo(), true);
    return b;
}

Processor::Processor()
    : AudioProcessor (makeBuses()),
      apvts (*this, nullptr, "STEMPEL", createLayout())
{
    for (int t = 0; t < numTracks; ++t)
    {
        auto P = [&] (const char* s) { return apvts.getParameter (tp (t, s)); };
        pPitch[(size_t) t] = dynamic_cast<juce::AudioParameterFloat*> (P (tid::pitch));
        pDecay[(size_t) t] = dynamic_cast<juce::AudioParameterFloat*> (P (tid::decay));
        pLevel[(size_t) t] = dynamic_cast<juce::AudioParameterFloat*> (P (tid::level));
        pPan[(size_t) t] = dynamic_cast<juce::AudioParameterFloat*> (P (tid::pan));
        pInk[(size_t) t] = dynamic_cast<juce::AudioParameterFloat*> (P (tid::ink));
        pWear[(size_t) t] = dynamic_cast<juce::AudioParameterFloat*> (P (tid::wear));
        pMaterial[(size_t) t] = dynamic_cast<juce::AudioParameterChoice*> (P (tid::material));
        pStamp[(size_t) t] = dynamic_cast<juce::AudioParameterChoice*> (P (tid::stamp));
        pOut[(size_t) t] = dynamic_cast<juce::AudioParameterChoice*> (P (tid::out));
        pMode[(size_t) t] = dynamic_cast<juce::AudioParameterChoice*> (P (tid::mode));
        pLength[(size_t) t] = dynamic_cast<juce::AudioParameterInt*> (P (tid::length));
        pEvery[(size_t) t] = dynamic_cast<juce::AudioParameterInt*> (P (tid::every));
        pMute[(size_t) t] = dynamic_cast<juce::AudioParameterBool*> (P (tid::mute));
        ink[(size_t) t] = 1.0f;
    }
    for (auto& pat : patterns)
        for (auto& row : pat)
            for (auto& s : row) s = 0;
    pending.reserve (128);
    events.ensureStorageAllocated (512);
    loadFactoryPreset (0);
}

bool Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto main = l.getMainOutputChannelSet();
    if (main != juce::AudioChannelSet::stereo() && main != juce::AudioChannelSet::mono()) return false;
    for (int i = 1; i < l.outputBuses.size(); ++i)
    {
        const auto& s = l.outputBuses.getReference (i);
        if (! s.isDisabled() && s != juce::AudioChannelSet::stereo() && s != juce::AudioChannelSet::mono()) return false;
    }
    return l.inputBuses.isEmpty();
}

void Processor::prepareToPlay (double sr, int block)
{
    sampleRate = sr;
    for (auto& v : voices) v.prepare (sr);
    voiceBuf.setSize (numTracks, juce::jmax (block, 512), false, false, true);
    juce::dsp::ProcessSpec spec { sr, (juce::uint32) juce::jmax (1, block), 2 };
    reverb.prepare (spec); reverb.reset();
    compEnv = 0.0f;
    gainSm.reset (sr, 0.03); driveSm.reset (sr, 0.05);
    gainSm.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue (pid::gain)->load()));
    driveSm.setCurrentAndTargetValue (apvts.getRawParameterValue (pid::drive)->load());
    readTrackParams();
    for (int t = 0; t < numTracks; ++t)
    {
        levelSm[(size_t) t].reset (sr, 0.02); panSm[(size_t) t].reset (sr, 0.02);
        levelSm[(size_t) t].setCurrentAndTargetValue (juce::Decibels::decibelsToGain (trk[(size_t) t].level, -40.0f));
        panSm[(size_t) t].setCurrentAndTargetValue (trk[(size_t) t].pan);
    }
    pending.clear();
    wasPlaying = false;
    lastStepDone = std::numeric_limits<juce::int64>::min();
    lastPpqEnd = -1.0;
}

void Processor::readTrackParams()
{
    for (size_t t = 0; t < (size_t) numTracks; ++t)
    {
        auto& p = trk[t];
        p.pitch = pPitch[t]->get(); p.decay = pDecay[t]->get();
        p.level = pLevel[t]->get(); p.pan = pPan[t]->get();
        p.ink = pInk[t]->get(); p.wear = pWear[t]->get();
        p.material = pMaterial[t]->getIndex(); p.stamp = pStamp[t]->getIndex();
        p.out = pOut[t]->getIndex(); p.mode = pMode[t]->getIndex();
        p.length = pLength[t]->get(); p.every = pEvery[t]->get();
        p.mute = pMute[t]->get();
    }
}

//==============================================================================
void Processor::setStep (int pattern, int track, int step, juce::uint8 v)
{
    if (! juce::isPositiveAndBelow (pattern, numPatterns) || ! juce::isPositiveAndBelow (track, numTracks)
        || ! juce::isPositiveAndBelow (step, numSteps)) return;
    patterns[(size_t) pattern][(size_t) track][(size_t) step] = (juce::uint8) juce::jlimit (0, 2, (int) v);
    auto& tv = view[(size_t) track];
    tv.printed[(size_t) step] = tv.ink.load();     // a new mark shows the ink the stamp has now
    tv.dropped[(size_t) step] = false;
}

void Processor::clearPattern (int p)
{
    if (! juce::isPositiveAndBelow (p, numPatterns)) return;
    for (auto& row : patterns[(size_t) p]) for (auto& s : row) s = 0;
}

void Processor::copyPattern (int from, int to)
{
    if (! juce::isPositiveAndBelow (from, numPatterns) || ! juce::isPositiveAndBelow (to, numPatterns) || from == to) return;
    for (size_t t = 0; t < (size_t) numTracks; ++t)
        for (size_t s = 0; s < (size_t) numSteps; ++s)
            patterns[(size_t) to][t][s] = patterns[(size_t) from][t][s].load();
}

void Processor::requestPattern (int p)
{
    if (! juce::isPositiveAndBelow (p, numPatterns)) return;
    requestedPattern = p;
    if (! playing.load()) activePattern = p;
}

juce::String Processor::patternToString (int p) const
{
    juce::String s;
    s.preallocateBytes ((size_t) (numTracks * numSteps + 8));
    for (int t = 0; t < numTracks; ++t)
        for (int i = 0; i < numSteps; ++i)
            s << juce::String::charToString ((juce::juce_wchar) ('0' + getStep (p, t, i)));
    return s;
}

void Processor::patternFromString (int p, const juce::String& s)
{
    if (! juce::isPositiveAndBelow (p, numPatterns)) return;
    for (int t = 0; t < numTracks; ++t)
        for (int i = 0; i < numSteps; ++i)
        {
            const int k = t * numSteps + i;
            const int v = k < s.length() ? (int) (s[k] - '0') : 0;
            patterns[(size_t) p][(size_t) t][(size_t) i] = (juce::uint8) juce::jlimit (0, 2, v);
        }
}

//==============================================================================
void Processor::updatePrintedForRestamp (int t)
{
    auto& tv = view[(size_t) t];
    for (auto& d : tv.dropped) d = false;
    for (auto& p : tv.printed) p = ink[(size_t) t];
}

void Processor::doRestamp (int t, bool fresh)
{
    // the stamp goes back onto the ink pad: never quite the same amount twice
    ink[(size_t) t] = trk[(size_t) t].ink * (fresh ? 1.0f : 0.93f + 0.07f * rand.nextFloat());
    view[(size_t) t].ink = ink[(size_t) t];
    ++view[(size_t) t].restamps;
    updatePrintedForRestamp (t);
}

void Processor::sequenceStep (juce::int64 s, int offset, int stepsPerBar, juce::Array<Event>& evs, int n)
{
    auto floorMod = [] (juce::int64 a, juce::int64 m) { const auto r = a % m; return r < 0 ? r + m : r; };
    const float fadeDrop = apvts.getRawParameterValue (pid::fadeDrop)->load();
    const float fadeSmear = apvts.getRawParameterValue (pid::fadeSmear)->load();

    if (floorMod (s, stepsPerBar) == 0)
    {
        const auto bar = (s - floorMod (s, stepsPerBar)) / stepsPerBar;
        barCount = (int) bar;
        if (requestedPattern.load() != activePattern.load()) activePattern = requestedPattern.load();
        if (bar > 0)
            for (int t = 0; t < numTracks; ++t)
            {
                const auto& p = trk[(size_t) t];
                if (p.mode == modeEvery && bar % juce::jmax (1, p.every) == 0) doRestamp (t, false);
                else if (p.mode == modeRandom && rand.nextFloat() < 1.0f / (float) juce::jmax (1, p.every)) doRestamp (t, false);
            }
    }

    const int pat = activePattern.load();
    for (int t = 0; t < numTracks; ++t)
    {
        const auto& p = trk[(size_t) t];
        auto& tv = view[(size_t) t];
        const int L = juce::jlimit (1, numSteps, p.length);
        const int pos = (int) floorMod (s, L);
        tv.pos = pos;
        if (pos == 0 && p.mode == modeEmpty && ink[(size_t) t] < 0.06f) doRestamp (t, false);

        const auto v = patterns[(size_t) pat][(size_t) t][(size_t) pos].load();
        if (v == 0 || p.mute) continue;

        int hitsPerPass = 0;
        for (int i = 0; i < L; ++i) if (patterns[(size_t) pat][(size_t) t][(size_t) i].load() != 0) ++hitsPerPass;

        const float printedInk = ink[(size_t) t];
        const float pale = 1.0f - printedInk;
        const bool dropped = printedInk < 0.015f || rand.nextFloat() < fadeDrop * pale * pale * 0.9f;
        tv.printed[(size_t) pos] = printedInk;
        tv.dropped[(size_t) pos] = dropped;
        ++tv.hits;
        // the stamp loses ink with every print: "wear" per pass, spread over the prints of one pass
        ink[(size_t) t] = juce::jmax (0.0f, printedInk - p.wear / (float) juce::jmax (1, hitsPerPass));
        tv.ink = ink[(size_t) t];
        if (dropped) continue;

        const float vel = v == 2 ? 1.0f : 0.72f;
        // a worn print also smears in time (only ever later: the hand hesitates)
        const int delay = (int) (fadeSmear * std::pow (pale, 1.2f) * rand.nextFloat() * 0.035f * (float) sampleRate);
        const int at = offset + delay;
        if (at < n) evs.add ({ at, t, vel, printedInk });
        else pending.push_back ({ at - n, t, vel, printedInk, true });
    }
}

void Processor::startHit (const Event& e)
{
    const auto& p = trk[(size_t) e.track];
    const float pale = 1.0f - juce::jlimit (0.0f, 1.0f, e.ink);
    const float fadeVol = apvts.getRawParameterValue (pid::fadeVol)->load();
    const float fadeTone = apvts.getRawParameterValue (pid::fadeTone)->load();
    const float fadeDrop = apvts.getRawParameterValue (pid::fadeDrop)->load();
    HitSettings h;
    h.pitch = p.pitch; h.decay = p.decay; h.material = p.material; h.stamp = p.stamp;
    h.vel = e.vel;
    const float inkVol = juce::jmap (fadeVol, 1.0f, std::pow (juce::jlimit (0.0f, 1.0f, e.ink), 0.8f));
    h.amp = std::pow (e.vel, 1.2f) * inkVol;
    h.dull = fadeTone * std::pow (pale, 0.9f);
    h.brittle = fadeDrop * std::pow (pale, 1.3f);
    voices[(size_t) e.track].trigger (h, ++hitSeed);
}

//==============================================================================
void Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (n <= 0) return;
    if (voiceBuf.getNumSamples() < n) voiceBuf.setSize (numTracks, n, false, false, true);   // should not happen
    readTrackParams();
    events.clearQuick();

    // requests from the interface
    if (freshRequest.exchange (false)) for (int t = 0; t < numTracks; ++t) doRestamp (t, true);
    const auto rq = restampRequests.exchange (0);
    for (int t = 0; t < numTracks; ++t) if (rq & (1u << t)) doRestamp (t, false);
    const auto aq = auditionRequests.exchange (0);
    for (int t = 0; t < numTracks; ++t) if (aq & (1u << t)) events.add ({ 0, t, 0.85f, 1.0f });

    // hits delayed from earlier blocks
    for (size_t i = 0; i < pending.size();)
    {
        if (pending[i].delay < n)
        {
            events.add ({ pending[i].delay, pending[i].track, pending[i].vel, pending[i].ink });
            pending[i] = pending.back(); pending.pop_back();
        }
        else { pending[i].delay -= n; ++i; }
    }

    // MIDI
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int pos = juce::jlimit (0, n - 1, meta.samplePosition);
        if (m.isNoteOn())
        {
            const int note = m.getNoteNumber();
            if (note >= midimap::playFirst && note < midimap::playFirst + numTracks)
            {
                const int t = note - midimap::playFirst;
                events.add ({ pos, t, juce::jlimit (0.05f, 1.0f, m.getFloatVelocity()), ink[(size_t) t] });
            }
            else if (note >= midimap::restampFirst && note < midimap::restampFirst + numTracks) doRestamp (note - midimap::restampFirst, false);
            else if (note == midimap::restampAll) for (int t = 0; t < numTracks; ++t) doRestamp (t, false);
            else if (note >= midimap::patternFirst && note < midimap::patternFirst + numPatterns) requestPattern (note - midimap::patternFirst);
        }
        else if (m.isProgramChange() && m.getProgramChangeNumber() < numPatterns)
            requestPattern (m.getProgramChangeNumber());
    }

    // transport: the host's, or (Standalone) our own
    bool hostTime = false, isPlaying = false;
    double ppq0 = 0.0, bpm = 120.0;
    int num = 4, den = 4;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto ppq = pos->getPpqPosition())
            {
                hostTime = true;
                ppq0 = *ppq;
                isPlaying = pos->getIsPlaying();
                if (auto b = pos->getBpm()) bpm = *b;
                if (auto ts = pos->getTimeSignature()) { num = ts->numerator; den = ts->denominator; }
            }
    if (! hostTime)
    {
        bpm = apvts.getRawParameterValue (pid::tempo)->load();
        isPlaying = apvts.getRawParameterValue (pid::run)->load() > 0.5f;
        if (isPlaying && ! wasPlaying) internalPpq = 0.0;
        ppq0 = internalPpq;
        if (isPlaying) internalPpq += (double) n * bpm / 60.0 / sampleRate;
    }
    bpm = juce::jlimit (20.0, 999.0, bpm);

    if (isPlaying && ! wasPlaying)
    {
        // a fresh sheet: every stamp starts freshly inked
        activePattern = requestedPattern.load();
        for (int t = 0; t < numTracks; ++t) doRestamp (t, true);
        lastStepDone = std::numeric_limits<juce::int64>::min();
        lastPpqEnd = -1.0;
    }
    if (! isPlaying)
    {
        if (wasPlaying) for (auto& v : view) v.pos = -1;
        activePattern = requestedPattern.load();
    }
    playing = isPlaying;
    wasPlaying = isPlaying;

    if (isPlaying)
    {
        const double ppqPerSample = bpm / 60.0 / sampleRate;
        const double ppq1 = ppq0 + (double) n * ppqPerSample;
        // jumped (loop, locate)? then forget which steps were done
        if (lastPpqEnd >= 0.0 && std::abs (ppq0 - lastPpqEnd) > 4.0 * ppqPerSample + 1.0e-6)
            lastStepDone = std::numeric_limits<juce::int64>::min();
        const int stepsPerBar = juce::jmax (1, juce::roundToInt ((double) num * 4.0 / (double) juce::jmax (1, den) * 4.0));
        const double swing = apvts.getRawParameterValue (pid::swing)->load();
        const auto s0 = (juce::int64) std::floor (ppq0 * 4.0) - 1, s1 = (juce::int64) std::floor (ppq1 * 4.0);
        for (auto s = s0; s <= s1; ++s)
        {
            const double t = 0.25 * ((double) s + ((s & 1) != 0 ? swing * 0.5 : 0.0));
            if (t >= ppq0 && t < ppq1 && s > lastStepDone)
            {
                const int off = juce::jlimit (0, n - 1, (int) ((t - ppq0) / ppqPerSample));
                sequenceStep (s, off, stepsPerBar, events, n);
                lastStepDone = s;
            }
        }
        lastPpqEnd = ppq1;
    }

    // render the voices, sample accurate
    std::sort (events.begin(), events.end(), [] (const Event& a, const Event& b) { return a.offset < b.offset; });
    voiceBuf.clear (0, n);
    for (int t = 0; t < numTracks; ++t)
    {
        float* d = voiceBuf.getWritePointer (t);
        int pos = 0;
        for (const auto& e : events)
        {
            if (e.track != t) continue;
            if (e.offset > pos) { voices[(size_t) t].render (d + pos, e.offset - pos); pos = e.offset; }
            startHit (e);
        }
        if (pos < n) voices[(size_t) t].render (d + pos, n - pos);
    }

    // mix: the sum, or a voice's own output
    auto mainBus = getBusBuffer (buffer, false, 0);
    const int mch = mainBus.getNumChannels();
    if (mch == 0) return;
    for (int t = 0; t < numTracks; ++t)
    {
        const auto& p = trk[(size_t) t];
        auto& lv = levelSm[(size_t) t];
        auto& pn = panSm[(size_t) t];
        lv.setTargetValue (juce::Decibels::decibelsToGain (p.level, -40.0f));
        pn.setTargetValue (p.pan);
        juce::AudioBuffer<float>* dest = &mainBus;
        juce::AudioBuffer<float> aux;
        if (p.out == outSingle && t + 1 < getBusCount (false))
        {
            aux = getBusBuffer (buffer, false, t + 1);
            if (aux.getNumChannels() > 0) dest = &aux;
        }
        const float* src = voiceBuf.getReadPointer (t);
        const int dch = dest->getNumChannels();
        float* L = dest->getWritePointer (0);
        float* R = dch > 1 ? dest->getWritePointer (1) : nullptr;
        for (int i = 0; i < n; ++i)
        {
            const float g = lv.getNextValue();
            const float a = (pn.getNextValue() + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
            const float x = src[i] * g;
            if (R != nullptr) { L[i] += x * std::cos (a) * 1.41421356f; R[i] += x * std::sin (a) * 1.41421356f; }
            else L[i] += x;
        }
    }

    // bus: saturation -> compressor -> room -> level + safety limiter
    driveSm.setTargetValue (apvts.getRawParameterValue (pid::drive)->load());
    const float comp = apvts.getRawParameterValue (pid::comp)->load();
    const float thrDb = -4.0f - 22.0f * comp, ratio = 1.0f + 5.0f * comp, makeUpDb = 7.0f * comp;
    const float atk = 1.0f - std::exp (-1.0f / (0.003f * (float) sampleRate));
    const float relc = 1.0f - std::exp (-1.0f / (0.12f * (float) sampleRate));
    float* L = mainBus.getWritePointer (0);
    float* R = mch > 1 ? mainBus.getWritePointer (1) : nullptr;
    for (int i = 0; i < n; ++i)
    {
        float l = L[i], r = R != nullptr ? R[i] : l;
        const float k = driveSm.getNextValue();
        if (k > 0.002f)
        {
            const float d = 1.0f + 6.0f * k, mk = (1.0f + 0.8f * k) / d;
            l = std::tanh (l * d) * mk; r = std::tanh (r * d) * mk;
        }
        if (comp > 0.002f)
        {
            const float det = juce::jmax (std::abs (l), std::abs (r));
            compEnv += (det > compEnv ? atk : relc) * (det - compEnv);
            const float envDb = juce::Decibels::gainToDecibels (compEnv, -100.0f);
            const float over = envDb - thrDb;
            const float gr = over > 0.0f ? over * (1.0f - 1.0f / ratio) : 0.0f;
            const float g = juce::Decibels::decibelsToGain (makeUpDb - gr);
            l *= g; r *= g;
        }
        L[i] = l; if (R != nullptr) R[i] = r;
    }

    const float room = apvts.getRawParameterValue (pid::room)->load();
    if (R != nullptr && room > 0.001f)
    {
        juce::dsp::Reverb::Parameters rp;
        rp.roomSize = 0.2f + 0.45f * room;
        rp.damping = 0.5f;
        rp.wetLevel = room * 0.55f;
        rp.dryLevel = 1.0f - room * 0.25f;
        rp.width = 0.9f;
        reverb.setParameters (rp);
        juce::dsp::AudioBlock<float> blk (mainBus);
        reverb.process (juce::dsp::ProcessContextReplacing<float> (blk));
    }

    gainSm.setTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue (pid::gain)->load()));
    for (int i = 0; i < n; ++i)
    {
        const float g = gainSm.getNextValue();
        for (int ch = 0; ch < mch; ++ch)
        {
            auto* d = mainBus.getWritePointer (ch);
            const float x = d[i] * g;
            d[i] = std::abs (x) < 0.8f ? x : std::copysign (0.8f + 0.2f * std::tanh ((std::abs (x) - 0.8f) / 0.2f), x);
        }
    }
}

// after a preset or a project is loaded: every stamp is freshly inked (the audio thread does it,
// the interface shows it right away)
void Processor::showFreshInk()
{
    freshRequest = true;
    for (size_t t = 0; t < (size_t) numTracks; ++t)
    {
        const float v = pInk[t]->get();
        view[t].ink = v;
        for (auto& p : view[t].printed) p = v;
        for (auto& d : view[t].dropped) d = false;
    }
}

//==============================================================================
const juce::String Processor::getProgramName (int i)
{
    const auto& p = factoryPresets();
    return juce::isPositiveAndBelow (i, (int) p.size()) ? p[(size_t) i].name : juce::String();
}

void Processor::loadFactoryPreset (int index)
{
    const auto& all = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) all.size())) return;
    const auto& p = all[(size_t) index];
    // start from defaults so presets do not inherit stray settings (the Standalone transport stays)
    for (auto* param : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
            if (rp->getParameterID() != pid::tempo && rp->getParameterID() != pid::run)
                rp->setValueNotifyingHost (rp->getDefaultValue());
    for (auto& [id, v] : p.values)
        if (auto* rp = apvts.getParameter (id))
            rp->setValueNotifyingHost (rp->convertTo0to1 (v));
    if (! keepPatterns)
    {
        for (int i = 0; i < numPatterns; ++i) clearPattern (i);
        for (size_t i = 0; i < p.patterns.size() && i < (size_t) numPatterns; ++i)
            for (size_t t = 0; t < (size_t) numTracks; ++t)
            {
                const char* row = p.patterns[i][t];
                for (int s = 0; row != nullptr && row[s] != 0 && s < numSteps; ++s)
                    patterns[i][t][(size_t) s] = (juce::uint8) (row[s] == 'X' ? 2 : (row[s] == 'x' ? 1 : 0));
            }
        requestedPattern = 0;
        if (! playing.load()) activePattern = 0;
    }
    showFreshInk();
    presetName = p.name; currentPreset = index;
    ++presetVersion;
}

//==============================================================================
void Processor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    juce::String all;
    for (int p = 0; p < numPatterns; ++p) all << patternToString (p);
    state.setProperty ("patterns", all, nullptr);
    state.setProperty ("pattern", requestedPattern.load(), nullptr);
    state.setProperty ("preset", presetName, nullptr);
    state.setProperty ("presetIndex", currentPreset, nullptr);
    state.setProperty ("keepPatterns", keepPatterns, nullptr);
    state.setProperty ("version", JucePlugin_VersionString, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void Processor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (! xml || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);
    const juce::String all = state.getProperty ("patterns", "");
    const int pat = state.getProperty ("pattern", 0);
    presetName = state.getProperty ("preset", "Init").toString();
    currentPreset = state.getProperty ("presetIndex", 0);
    keepPatterns = state.getProperty ("keepPatterns", false);
    for (auto key : { "patterns", "pattern", "preset", "presetIndex", "keepPatterns", "version" })
        state.removeProperty (key, nullptr);
    apvts.replaceState (state);
    if (all.isNotEmpty())
        for (int p = 0; p < numPatterns; ++p)
            patternFromString (p, all.substring (p * numTracks * numSteps, (p + 1) * numTracks * numSteps));
    requestedPattern = juce::jlimit (0, numPatterns - 1, pat);
    activePattern = requestedPattern.load();
    showFreshInk();
    ++presetVersion;
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new st::Processor(); }
