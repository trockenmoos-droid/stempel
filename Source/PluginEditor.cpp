#include "PluginEditor.h"

namespace st
{
using namespace ui;

static constexpr int W = 1200, H = 800;
static const juce::Rectangle<int> sheetArea { 30, 128, 820, ui::SheetView::rulerH + numTracks * ui::SheetView::rowH };
static constexpr int panelX = 880, panelW = 290;

static juce::Image makeBackdrop()
{
    juce::Image img (juce::Image::RGB, W, H, true);
    juce::Graphics g (img);
    // moss around the sheet
    g.setGradientFill (juce::ColourGradient (col::moss, 0, 0, col::mossDeep, (float) W, (float) H, false));
    g.fillAll();
    juce::Random r (7);
    for (int i = 0; i < 900; ++i)
    {
        g.setColour ((r.nextBool() ? col::lichen : juce::Colour (0xff3d5233)).withAlpha (0.05f + 0.08f * r.nextFloat()));
        const float s = 1.0f + r.nextFloat() * 2.5f;
        g.fillEllipse (r.nextFloat() * W, r.nextFloat() * H, s, s);
    }
    // the deckle-edged sheet of handmade paper
    const auto sheet = juce::Rectangle<float> (9, 9, W - 18, H - 18);
    juce::Path deckle;
    auto edge = [&] (juce::Point<float> a, juce::Point<float> b, int seed)
    {
        const float len = a.getDistanceFrom (b);
        const auto n = (b - a) / len; const juce::Point<float> nrm { -n.y, n.x };
        for (float t = 0; t < len; t += 3.0f)
        {
            const float j = (jitter ((int) t, seed) - 0.5f) * 3.4f + (jitter ((int) (t / 17), seed + 9) - 0.5f) * 3.0f;
            deckle.lineTo (a + n * t + nrm * j);
        }
    };
    deckle.startNewSubPath (sheet.getTopLeft());
    edge (sheet.getTopLeft(), sheet.getTopRight(), 21);
    edge (sheet.getTopRight(), sheet.getBottomRight(), 22);
    edge (sheet.getBottomRight(), sheet.getBottomLeft(), 23);
    edge (sheet.getBottomLeft(), sheet.getTopLeft(), 24);
    deckle.closeSubPath();
    for (int i = 8; i > 0; --i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.05f));
        g.fillPath (deckle, juce::AffineTransform::translation (1.0f, (float) i * 0.6f));
    }
    auto paper = makePaper (W, H, 17);
    g.saveState();
    g.reduceClipRegion (deckle);
    g.setOpacity (1.0f);
    g.drawImageAt (paper, 0, 0);

    // Christoph's ink drawings as the frame of the sheet: strong at the edges, faint towards the controls
    struct Trace { const char* file; float x, y, w, h, alpha; bool flip; };
    const Trace traces[] = {
        { "04_Strudel.jpg",       (float) W - 250, (float) H - 330, 300, 425, 0.20f, false },  // bottom right corner
        { "05_Molekuel.jpg",      -110,            (float) H - 250, 230, 323, 0.17f, false },  // bottom left corner
        { "06_Zufallsmuster.jpg", (float) W - 190, -150,            260, 367, 0.15f, true },   // top right corner
        { "01_Glueck.jpg",        -90,             -120,            200, 250, 0.16f, false },  // top left corner
        { "03_Synapse.jpg",       (float) panelX - 40, 560,         170, 259, 0.08f, false },  // behind the MIDI notes
    };
    for (auto& t : traces)
        if (auto im = inkTrace (t.file, (int) t.w, (int) t.h); im.isValid())
        {
            g.setOpacity (t.alpha);
            if (t.flip) g.drawImageTransformed (im, juce::AffineTransform::scale (-1.0f, 1.0f).translated (t.x + t.w, t.y));
            else g.drawImageAt (im, (int) t.x, (int) t.y);
        }
    g.setOpacity (1.0f);
    // a fingerprint in seal red: the hand that holds the stamp
    if (auto fp = inkTrace ("02_Fingerabdruck.jpg", 120, 191, col::seal); fp.isValid())
    {
        g.setOpacity (0.13f);
        g.drawImageTransformed (fp, juce::AffineTransform::rotation (0.5f).translated ((float) sheetArea.getRight() - 40.0f, (float) sheetArea.getBottom() - 10.0f));
        g.setOpacity (1.0f);
    }

    for (int i = 0; i < 6; ++i)
    {
        g.setColour (col::paperDk.withAlpha (0.06f));
        g.strokePath (deckle, juce::PathStrokeType (14.0f - (float) i * 2.0f));
    }
    g.restoreState();
    return img;
}

// the title, slightly bled into the paper
static void drawTitle (juce::Graphics& g, const juce::String& text, float x, float y, float size)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (font (size, true, 0.22f), text, x, y);
    juce::Path p;
    ga.createPath (p);
    for (int i = 0; i < 4; ++i)
    {
        g.setColour (col::ink.withAlpha (0.035f + 0.02f * (float) i));
        g.strokePath (p, juce::PathStrokeType (7.0f - (float) i * 1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                      juce::AffineTransform::translation (0.4f * (float) i, 0.8f));
    }
    g.setColour (col::ink);
    g.fillPath (p);
}

//==============================================================================
Editor::Editor (Processor& p) : AudioProcessorEditor (p), proc (p), sheet (p), slots (p)
{
    setLookAndFeel (&look);
    backdrop = makeBackdrop();
    addAndMakeVisible (sheet);
    addAndMakeVisible (slots);
    addAndMakeVisible (allBtn);
    allBtn.onClick = [this] { proc.restampAll(); };
    allBtn.setTooltip (U ("Alle Stempel neu in die Farbe drücken (MIDI: G#2)"));
    sheet.onSelect = [this] (int t) { selectTrack (t); };

    auto& s = proc.apvts;
    auto knob = [&] (const char* id, const juce::String& n)
    {
        auto* k = new Knob (s, id, n); owned.add (k); knobs[id] = k; addAndMakeVisible (k); return k;
    };
    knob (pid::fadeVol, U ("Lautstärke"))->slider.setTooltip (U ("Wie viel leiser ein blasser Abdruck klingt"));
    knob (pid::fadeTone, "Helligkeit")->slider.setTooltip (U ("Wie viel dumpfer ein blasser Abdruck klingt (weicherer Anschlag, weniger Höhen)"));
    knob (pid::fadeDrop, "Aussetzer")->slider.setTooltip (U ("Blasse Abdrücke fallen öfter ganz aus und werden brüchig (kleine Lücken im Klang)"));
    knob (pid::fadeSmear, "Verwischen")->slider.setTooltip (U ("Blasse Abdrücke kommen ein wenig später (bis 35 ms) - die Hand zögert"));
    knob (pid::swing, "Swing");
    knob (pid::drive, U ("Sättigung"));
    knob (pid::comp, "Kompressor");
    knob (pid::room, "Raum");
    knob (pid::gain, "Pegel");

    if (proc.isStandalone())
    {
        runBtn = std::make_unique<Toggle> (s, pid::run, "LAUF");
        runBtn->setTooltip (U ("Standalone: eigener Takt. Im Plug-in läuft STEMPEL mit dem Transport der DAW."));
        addAndMakeVisible (*runBtn);
        tempoSlider.setSliderStyle (juce::Slider::LinearBar);
        tempoSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        tempoSlider.setColour (juce::Slider::trackColourId, col::green.withAlpha (0.35f));
        tempoSlider.setColour (juce::Slider::backgroundColourId, col::paperDk.withAlpha (0.6f));
        tempoSlider.setColour (juce::Slider::textBoxTextColourId, col::ink);
        tempoSlider.setColour (juce::Slider::textBoxOutlineColourId, col::inkFaint);
        tempoAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, pid::tempo, tempoSlider);
        tempoSlider.setTextValueSuffix (" BPM");
        tempoSlider.setNumDecimalPlacesToDisplay (0);
        addAndMakeVisible (tempoSlider);
    }

    for (auto* b : { &prevBtn, &nextBtn, &presetBtn, &keepBtn, &auditionBtn, &restampBtn }) addAndMakeVisible (b);
    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (1); };
    presetBtn.onClick = [this] { showPresetMenu(); };
    keepBtn.setClickingTogglesState (true);
    keepBtn.setToggleState (proc.keepPatterns, juce::dontSendNotification);
    keepBtn.onClick = [this] { proc.keepPatterns = keepBtn.getToggleState(); };
    keepBtn.setTooltip (U ("Presets wechseln nur die Klänge, deine Muster bleiben"));
    auditionBtn.onClick = [this] { proc.audition (selected); };
    auditionBtn.setTooltip (U ("Die Stimme einmal frisch gestempelt hören (MIDI: C1-G1)"));
    restampBtn.onClick = [this] { proc.restamp (selected); };
    restampBtn.setTooltip (U ("Diese Spur nachstempeln (MIDI: C2-G2)"));

    setSize (W, H);
    selectTrack (0);
    startTimerHz (30);
}

Editor::~Editor() { stopTimer(); setLookAndFeel (nullptr); }

void Editor::selectTrack (int t)
{
    selected = juce::jlimit (0, numTracks - 1, t);
    sheet.selected = selected;
    tKnobs.clear(); tChoices.clear(); muteBtn.reset();
    trackOwned.clear();
    auto& s = proc.apvts;
    auto knob = [&] (const char* suffix, const juce::String& n, const juce::String& tip)
    {
        auto* k = new Knob (s, tp (selected, suffix), n); trackOwned.add (k); tKnobs[suffix] = k; addAndMakeVisible (k);
        if (tip.isNotEmpty()) k->slider.setTooltip (tip);
    };
    auto choice = [&] (const char* suffix, const juce::String& n, const juce::String& tip)
    {
        auto* c = new Choice (s, tp (selected, suffix), n); trackOwned.add (c); tChoices[suffix] = c; addAndMakeVisible (c);
        c->box.setTooltip (tip);
        c->box.onChange = [this] { layoutTrackPanel(); sheet.repaint(); repaint(); };
    };
    choice (tid::material, "MATERIAL", U ("Worauf gestempelt wird: Holz, Stein, Papier, Filz oder Metall (Physical Modeling)"));
    choice (tid::stamp, "STEMPEL", U ("Woraus der Stempel ist: Holz = fest, Stein = hart und hell, Gummi = weich und rund"));
    knob (tid::pitch, U ("Tonhöhe"), {});
    knob (tid::decay, "Abklingen", {});
    knob (tid::level, U ("Lautstärke"), {});
    knob (tid::pan, "Panorama", {});
    choice (tid::out, "AUSGANG", U ("Summe = mit Sättigung, Kompressor und Raum. Einzeln = trocken auf den eigenen Ausgang \"Stimme n\""));
    knob (tid::length, U ("Länge"), U ("Schritte dieser Spur (1-16). Verschiedene Längen ergeben Polymetrik."));
    knob (tid::ink, "Farbmenge", U ("Wie satt ein frisch eingefärbter Stempel druckt"));
    knob (tid::wear, "Abnutzung", U ("Wie viel Farbe pro Durchlauf verloren geht"));
    knob (tid::every, "Takte", U ("n Takte: bei \"alle n Takte\" der Abstand, bei \"Zufall\" im Schnitt einmal in n Takten"));
    choice (tid::mode, "NACHSTEMPELN", U ("Wann der Stempel neu in die Farbe kommt. Taste und MIDI-Note gehen immer."));
    muteBtn = std::make_unique<Toggle> (s, tp (selected, tid::mute), "STUMM");
    muteBtn->onClick = [this] { sheet.repaint(); };
    addAndMakeVisible (*muteBtn);
    layoutTrackPanel();
    repaint();
}

void Editor::paint (juce::Graphics& g)
{
    g.drawImageAt (backdrop, 0, 0);

    drawTitle (g, "STEMPEL", 32, 58, 34.0f);
    // a small seal next to the title
    {
        const auto r = juce::Rectangle<float> (234, 30, 30, 30);
        g.setColour (col::seal);
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (col::paper);
        g.drawRoundedRectangle (r.reduced (3.5f), 1.5f, 1.2f);
        g.fillRect (r.getCentreX() - 1.0f, r.getY() + 7.0f, 2.0f, 16.0f);
        g.fillRect (r.getX() + 8.0f, r.getCentreY() - 1.0f, 14.0f, 2.0f);
    }
    brushStroke (g, 34, 222, 68, 3.0f, col::seal, 11);
    g.setColour (col::inkSoft);
    g.setFont (font (12.5f, false, 0.05f));
    g.drawText (U ("Drum Machine · verblassende Abdrücke"), 280, 26, 260, 18, juce::Justification::centredLeft);
    g.setColour (col::inkFaint);
    g.drawText (U ("by trockenmoos  ·  v") + juce::String (JucePlugin_VersionString), 280, 44, 260, 18, juce::Justification::centredLeft);

    g.setColour (col::ink);
    g.setFont (font (11.5f, true, 0.18f));
    g.drawText ("MUSTER", 32, 86, 70, 28, juce::Justification::centredLeft);
    if (! proc.playing.load())
    {
        g.setColour (col::inkFaint);
        g.setFont (font (11.0f, false, 0.02f));
        g.drawText (proc.isStandalone() ? U ("gestoppt - LAUF startet") : U ("wartet auf den Transport der DAW"),
                    410, 86, 190, 28, juce::Justification::centredLeft);
    }

    for (auto& gr : groups)
    {
        g.setColour (gr.seal ? col::seal : col::ink);
        g.setFont (font (11.5f, true, 0.18f));
        g.drawText (gr.title, gr.area.getX(), gr.area.getY(), gr.area.getWidth(), 16, juce::Justification::centredLeft);
        const float tw = juce::GlyphArrangement::getStringWidth (font (11.5f, true, 0.18f), gr.title);
        brushStroke (g, (float) gr.area.getX() + tw + 10, (float) gr.area.getRight() - 4, (float) gr.area.getY() + 9, 1.3f,
                     gr.seal ? col::seal.withAlpha (0.7f) : col::inkFaint, gr.title.hashCode() & 0xff);
    }

    // MIDI map
    {
        auto r = juce::Rectangle<int> (panelX, 612, panelW, 120);
        g.setColour (col::ink);
        g.setFont (font (11.5f, true, 0.18f));
        g.drawText ("MIDI", r.removeFromTop (20), juce::Justification::centredLeft);
        g.setFont (font (11.5f, false, 0.02f));
        const char* lines[] = { "C1 - G1   Stimme 1-8 spielen", "C2 - G2   Spur 1-8 nachstempeln", "G#2         alles nachstempeln",
                                "C3 - G3   Muster 1-8 (Program Change 0-7)" };
        for (auto* l : lines)
        {
            g.setColour (col::inkSoft);
            g.drawText (U (l), r.removeFromTop (18), juce::Justification::centredLeft);
        }
    }

    // seal of the label, in seal red as on a print
    const auto seal = juce::Rectangle<float> ((float) W - 82, (float) H - 70, 48, 48);
    g.setColour (col::seal.withAlpha (0.9f));
    g.fillRoundedRectangle (seal, 6.0f);
    g.setColour (col::paper);
    g.drawRoundedRectangle (seal.reduced (4), 3.5f, 0.9f);
    g.setFont (font (8.0f, true, 0.04f));
    g.drawText ("TROCKEN", seal.withTrimmedBottom (24).withTrimmedTop (8), juce::Justification::centred);
    g.drawText ("MOOS", seal.withTrimmedTop (24).withTrimmedBottom (8), juce::Justification::centred);
}

void Editor::layoutTrackPanel()
{
    if (tKnobs.empty()) return;
    const int x0 = panelX, kw = 72, kh = 92;
    tChoices[tid::material]->setBounds (x0, 150, 140, 42);
    tChoices[tid::stamp]->setBounds (x0 + 150, 150, 140, 42);
    {
        int x = x0;
        for (auto* id : { tid::pitch, tid::decay, tid::level, tid::pan }) { tKnobs[id]->setBounds (x, 200, kw, kh); x += kw + 1; }
    }
    tChoices[tid::out]->setBounds (x0, 298, 140, 42);
    auditionBtn.setBounds (x0 + 150, 313, 140, 27);

    {
        int x = x0;
        for (auto* id : { tid::length, tid::ink, tid::wear, tid::every }) { tKnobs[id]->setBounds (x, 386, kw, kh); x += kw + 1; }
    }
    tChoices[tid::mode]->setBounds (x0, 484, 180, 42);
    muteBtn->setBounds (x0 + 190, 499, 100, 27);
    restampBtn.setBounds (x0, 540, panelW, 28);

    groups.erase (std::remove_if (groups.begin(), groups.end(), [] (const Group& g) { return g.seal; }), groups.end());
    const auto mat = materialNames()[(int) proc.apvts.getRawParameterValue (tp (selected, tid::material))->load()];
    groups.push_back ({ "STIMME " + juce::String (selected + 1) + U ("  ·  ") + mat.toUpperCase(), { x0, 128, panelW, 20 }, true });
    groups.push_back ({ "SPUR " + juce::String (selected + 1), { x0, 362, panelW, 20 }, true });
}

void Editor::resized()
{
    // header: presets, Standalone transport
    auto hdr = juce::Rectangle<int> (W - 30 - 300, 26, 300, 28);
    nextBtn.setBounds (hdr.removeFromRight (28)); hdr.removeFromRight (4);
    prevBtn.setBounds (hdr.removeFromLeft (28)); hdr.removeFromLeft (4);
    presetBtn.setBounds (hdr);
    keepBtn.setBounds (W - 30 - 150, 62, 150, 24);
    if (runBtn) { runBtn->setBounds (560, 28, 70, 26); tempoSlider.setBounds (640, 28, 180, 26); }

    slots.setBounds (104, 86, 300, 28);
    allBtn.setBounds (sheetArea.getRight() - 250, 84, 250, 34);
    sheet.setBounds (sheetArea);

    groups.clear();
    auto group = [&] (const char* title, int x, int y, int w) { groups.push_back ({ U (title), { x, y, w, 20 } }); };
    const int kw = 76, kh = 92, y0 = 606;
    group ("ABNUTZUNG  (was ein blasser Abdruck tut)", 30, y0, 4 * kw);
    {
        int x = 30;
        for (auto* id : { pid::fadeVol, pid::fadeTone, pid::fadeDrop, pid::fadeSmear }) { knobs[id]->setBounds (x, y0 + 24, kw, kh); x += kw; }
    }
    group ("TAKT & BUS", 30 + 4 * kw + 40, y0, 5 * kw);
    {
        int x = 30 + 4 * kw + 40;
        for (auto* id : { pid::swing, pid::drive, pid::comp, pid::room, pid::gain }) { knobs[id]->setBounds (x, y0 + 24, kw, kh); x += kw; }
    }
    layoutTrackPanel();
}

void Editor::timerCallback()
{
    sheet.tick();
    slots.repaint();
    if (proc.presetVersion.load() != presetSeen)
    {
        presetSeen = proc.presetVersion.load();
        presetBtn.setButtonText (proc.getPresetName());
        keepBtn.setToggleState (proc.keepPatterns, juce::dontSendNotification);
        layoutTrackPanel();
        repaint();
    }
    int r = 0;
    for (auto& v : proc.view) r += v.restamps.load();
    if (r != restampSeen) { restampSeen = r; allBtn.flash = 1.0f; }
    if (allBtn.flash > 0.0f) { allBtn.flash = juce::jmax (0.0f, allBtn.flash - 0.12f); allBtn.repaint(); }
    if (proc.playing.load() != playingSeen) { playingSeen = proc.playing.load(); repaint (400, 84, 200, 32); }
}

void Editor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.loadFactoryPreset ((proc.getCurrentProgram() + d + n) % n);
}

void Editor::showPresetMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader ("Presets by trockenmoos");
    const auto& all = factoryPresets();
    juce::String cat;
    for (int i = 0; i < (int) all.size(); ++i)
    {
        if (all[(size_t) i].category != cat) { cat = all[(size_t) i].category; m.addSectionHeader (cat); }
        m.addItem (i + 1, all[(size_t) i].name, true, i == proc.getCurrentProgram() && proc.getPresetName() == all[(size_t) i].name);
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetBtn), [this] (int r) { if (r > 0) proc.loadFactoryPreset (r - 1); });
}
}
