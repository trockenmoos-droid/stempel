// STEMPEL — the sheet of paper (sequencer grid), the seal impressions, pattern slots
#pragma once
#include "Look.h"
#include "../PluginProcessor.h"
#include "BinaryData.h"

namespace st::ui
{
// ---------------------------------------------------------------------------- noise & paper
inline float hashf (int x, int y, int seed)
{
    uint32_t h = (uint32_t) x * 374761393u + (uint32_t) y * 668265263u + (uint32_t) seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float) ((h ^ (h >> 16)) & 0xffffff) / 16777215.0f;
}

inline float valueNoise (float x, float y, int seed)
{
    const int xi = (int) std::floor (x), yi = (int) std::floor (y);
    const float fx = x - (float) xi, fy = y - (float) yi;
    const float sx = fx * fx * (3 - 2 * fx), sy = fy * fy * (3 - 2 * fy);
    const float a = hashf (xi, yi, seed), b = hashf (xi + 1, yi, seed), c = hashf (xi, yi + 1, seed), d = hashf (xi + 1, yi + 1, seed);
    return a + (b - a) * sx + (c - a) * sy + (a - b - c + d) * sx * sy;
}

inline float fbm (float x, float y, int seed, int oct = 4)
{
    float v = 0, a = 0.5f, sum = 0;
    for (int o = 0; o < oct; ++o) { v += a * valueNoise (x, y, seed + o * 31); sum += a; x *= 2.03f; y *= 2.03f; a *= 0.5f; }
    return v / sum;
}

inline juce::Image makePaper (int w, int h, int seed, juce::Colour base = col::paper)
{
    juce::Image img (juce::Image::RGB, w, h, false);
    {
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const float mott = (fbm ((float) x / 160.0f, (float) y / 160.0f, seed, 4) - 0.5f) * 0.07f;
                const float cloud = (fbm ((float) x / 38.0f, (float) y / 38.0f, seed + 9, 3) - 0.5f) * 0.035f;
                const float grain = (hashf (x, y, seed + 3) - 0.5f) * 0.035f;
                const float k = 1.0f + mott + cloud + grain;
                bd.setPixelColour (x, y, juce::Colour::fromFloatRGBA (base.getFloatRed() * k, base.getFloatGreen() * k,
                                                                       base.getFloatBlue() * (k - 0.004f), 1.0f));
            }
    }
    juce::Graphics g (img);
    juce::Random r (seed + 1);
    const int nf = (w * h) / 1400;
    for (int i = 0; i < nf; ++i)
    {
        juce::Path p;
        float x = r.nextFloat() * (float) w, y = r.nextFloat() * (float) h, a = r.nextFloat() * 6.283f;
        p.startNewSubPath (x, y);
        const int seg = 2 + r.nextInt (4);
        for (int k = 0; k < seg; ++k)
        {
            a += (r.nextFloat() - 0.5f) * 1.4f;
            const float l = 3 + r.nextFloat() * 9;
            x += std::cos (a) * l; y += std::sin (a) * l;
            p.lineTo (x, y);
        }
        const bool dk = r.nextFloat() < 0.6f;
        g.setColour ((dk ? juce::Colour (0xff8f8676) : juce::Colours::white).withAlpha (dk ? 0.10f + 0.1f * r.nextFloat() : 0.25f));
        g.strokePath (p, juce::PathStrokeType (0.5f + r.nextFloat() * 0.6f));
    }
    return img;
}

// ---------------------------------------------------------------------------- Christoph's drawings
inline juce::Image drawingImage (const juce::String& file)
{
    for (int i = 0; i < StempelAssets::namedResourceListSize; ++i)
        if (file == StempelAssets::originalFilenames[i])
        {
            int size = 0;
            if (auto* data = StempelAssets::getNamedResource (StempelAssets::namedResourceList[i], size))
                return juce::ImageFileFormat::loadFrom (data, (size_t) size);
        }
    return {};
}

// one of the drawings as a transparent ink layer (only the ink, not his paper, not the coloured notes)
inline juce::Image inkTrace (const juce::String& file, int w, int h, juce::Colour ink = col::ink)
{
    auto src = drawingImage (file);
    if (! src.isValid()) return {};
    auto img = src.rescaled (w, h, juce::Graphics::highResamplingQuality);
    juce::Image out (juce::Image::ARGB, w, h, true);
    juce::Image::BitmapData in (img, juce::Image::BitmapData::readOnly);
    juce::Image::BitmapData bd (out, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const auto c = in.getPixelColour (x, y);
            const float l = 0.3f * c.getFloatRed() + 0.59f * c.getFloatGreen() + 0.11f * c.getFloatBlue();
            const float chroma = juce::jmax (c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue())
                               - juce::jmin (c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue());
            const float a = juce::jlimit (0.0f, 1.0f, (0.62f - l) * 2.6f) * (chroma > 0.18f ? 0.2f : 1.0f);
            bd.setPixelColour (x, y, ink.withAlpha (a));
        }
    return out;
}

// ---------------------------------------------------------------------------- seals
// A small square seal (rakkan) in cinnabar red. The sign cut into it shows the material.
// It is printed with more or less ink: a pale print loses whole patches, its edges break.
class SealArt
{
public:
    static constexpr int S = 64;

    static juce::Path glyph (int material, int seed)
    {
        juce::Path p;
        auto j = [seed] (int i) { return (jitter (i, seed) - 0.5f) * 3.0f; };
        switch (material)
        {
            case matWood:   // year rings and a knot
                for (int k = 0; k < 3; ++k)
                    p.addCentredArc (19 + j (k), 45 + j (k + 5), 9.0f + 9.0f * (float) k, 9.0f + 8.0f * (float) k, 0.0f,
                                     0.05f, juce::MathConstants<float>::halfPi - 0.05f, true);
                p.addEllipse (40 + j (9), 15 + j (10), 7, 7);
                break;
            case matStone:  // a crack
                p.startNewSubPath (13, 17 + j (1)); p.lineTo (27 + j (2), 29); p.lineTo (21, 38 + j (3));
                p.lineTo (38 + j (4), 45); p.lineTo (51, 37 + j (5));
                p.startNewSubPath (34, 15 + j (6)); p.lineTo (44 + j (7), 24); p.lineTo (41, 31);
                break;
            case matPaper:  // a fold and a dog-ear
                p.startNewSubPath (13, 51); p.lineTo (51, 13);
                p.startNewSubPath (36, 13); p.lineTo (51, 28);
                p.startNewSubPath (13, 29 + j (2)); p.lineTo (25 + j (3), 41);
                break;
            case matFelt:   // soft waves
                for (int k = 0; k < 3; ++k)
                {
                    const float y = 21.0f + 11.0f * (float) k + j (k);
                    p.startNewSubPath (12, y);
                    p.cubicTo (21, y - 6, 29, y + 6, 37, y); p.cubicTo (43, y - 5, 48, y + 4, 52, y);
                }
                break;
            default:        // metal: a ring with a bar
                p.addEllipse (19 + j (1), 19 + j (2), 26, 26);
                p.startNewSubPath (11, 32 + j (3)); p.lineTo (53, 32 + j (4));
                break;
        }
        return p;
    }

    // q = ink level 0..levels-1
    const juce::Image& get (int material, int track, int q)
    {
        q = juce::jlimit (0, levels - 1, q);
        const int key = ((material * numTracks) + track) * levels + q;
        auto it = cache.find (key);
        if (it != cache.end()) return it->second;
        return cache[key] = render (material, track, (float) q / (float) (levels - 1));
    }
    static constexpr int levels = 17;

private:
    static juce::Image render (int material, int track, float ink)
    {
        const int seed = 101 + track * 37 + material * 7;
        // shape: slightly irregular rounded square
        juce::Image shape (juce::Image::SingleChannel, S, S, true), cut (juce::Image::SingleChannel, S, S, true);
        {
            juce::Graphics g (shape);
            juce::Path outline;
            const int n = 48;
            for (int i = 0; i < n; ++i)
            {
                const float t = (float) i / (float) n * 4.0f;
                const int side = (int) t; const float u = t - (float) side;
                const float a = 4.0f, b = (float) S - 4.0f, w = (jitter (i, seed) - 0.5f) * 1.6f;
                juce::Point<float> pt;
                if (side == 0) pt = { a + (b - a) * u, a + w };
                else if (side == 1) pt = { b + w, a + (b - a) * u };
                else if (side == 2) pt = { b - (b - a) * u, b + w };
                else pt = { a + w, b - (b - a) * u };
                if (i == 0) outline.startNewSubPath (pt); else outline.lineTo (pt);
            }
            outline.closeSubPath();
            g.setColour (juce::Colours::white);
            g.fillPath (outline.createPathWithRoundedCorners (5.0f));
        }
        {
            juce::Graphics g (cut);
            g.setColour (juce::Colours::white);
            g.drawRoundedRectangle (8.5f, 8.5f, (float) S - 17.0f, (float) S - 17.0f, 3.0f, 2.2f);
            g.strokePath (glyph (material, seed), juce::PathStrokeType (3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        const auto full = col::seal, pale = juce::Colour (0xffcf6b57);
        const auto c = pale.interpolatedWith (full, std::pow (ink, 0.7f));
        juce::Image out (juce::Image::ARGB, S, S, true);
        juce::Image::BitmapData sd (shape, juce::Image::BitmapData::readOnly), cd (cut, juce::Image::BitmapData::readOnly);
        juce::Image::BitmapData od (out, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < S; ++y)
            for (int x = 0; x < S; ++x)
            {
                const float a0 = sd.getPixelColour (x, y).getFloatAlpha() * (1.0f - cd.getPixelColour (x, y).getFloatAlpha());
                if (a0 <= 0.0f) continue;
                const float f = fbm ((float) x / 13.0f, (float) y / 13.0f, seed, 4);
                const float gr = hashf (x, y, seed + 5);
                // patches go first where the paper is "high" (f), then the grain; the edge breaks earlier
                const float edge = juce::jmin (juce::jmin (x, S - 1 - x), juce::jmin (y, S - 1 - y)) < 9 ? 0.12f : 0.0f;
                float a = juce::jlimit (0.0f, 1.0f, (ink * 1.55f - (0.72f * f + 0.28f * gr) - edge * (1.0f - ink)) * 5.0f);
                if (gr > 0.94f) a *= 0.45f;              // paper grain shows through even a fresh print
                a *= 0.62f + 0.38f * ink;
                od.setPixelColour (x, y, c.withAlpha (a0 * a * 0.96f));
            }
        return out;
    }
    std::map<int, juce::Image> cache;
};

// a small rubber stamp (handle + block), drawn in ink
inline void drawStampIcon (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float press)
{
    const float cx = r.getCentreX(), w = r.getWidth();
    const float y0 = r.getY() + 2.0f + press * 3.0f;
    juce::Path p;
    p.addEllipse (cx - w * 0.17f, y0, w * 0.34f, w * 0.3f);                                      // knob
    p.addRoundedRectangle (cx - w * 0.07f, y0 + w * 0.26f, w * 0.14f, w * 0.28f, 1.5f);         // neck
    p.addRoundedRectangle (cx - w * 0.36f, y0 + w * 0.52f, w * 0.72f, w * 0.17f, 2.0f);          // block
    g.setColour (c);
    g.fillPath (p);
    g.setColour (col::seal.withAlpha (0.9f));
    g.fillRoundedRectangle (cx - w * 0.33f, y0 + w * 0.69f, w * 0.66f, w * 0.07f, 1.0f);          // the inked rubber
}

// ---------------------------------------------------------------------------- the sheet
class SheetView : public juce::Component, public juce::TooltipClient
{
public:
    static constexpr int headerW = 112, stampW = 38, cellX0 = 158, cellW = 36, beatGap = 6, rulerH = 22, rowH = 54;
    static int cellX (int s) { return cellX0 + s * cellW + (s / 4) * beatGap; }
    static int inkX() { return cellX (numSteps - 1) + cellW + 12; }

    explicit SheetView (Processor& p) : proc (p) { setRepaintsOnMouseActivity (true); }

    std::function<void (int)> onSelect;
    int selected = 0;

    void tick()
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        for (int t = 0; t < numTracks; ++t)
        {
            auto& tv = proc.view[(size_t) t];
            const int r = tv.restamps.load(), h = tv.hits.load();
            if (r != seenRestamps[(size_t) t]) { seenRestamps[(size_t) t] = r; restampAt[(size_t) t] = now; }
            if (h != seenHits[(size_t) t]) { seenHits[(size_t) t] = h; hitAt[(size_t) t] = now; hitStep[(size_t) t] = tv.pos.load(); }
        }
        repaint();
    }

    void resized() override
    {
        background = makePaper (juce::jmax (1, getWidth()), juce::jmax (1, getHeight()), 23, col::paper.brighter (0.02f));
        // a faint trace of a drawing under the grid, like a sheet that was used before
        if (auto t = inkTrace ("06_Zufallsmuster.jpg", 300, 423); t.isValid())
        {
            juce::Graphics g (background);
            g.setOpacity (0.06f);
            g.drawImageAt (t, getWidth() - 330, getHeight() - 360);
        }
    }

    void paint (juce::Graphics& g) override
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        g.drawImageAt (background, 0, 0);
        const int pat = proc.getActivePattern();
        auto& s = proc.apvts;

        // ruler: step numbers, beats as brush dots
        g.setFont (font (10.0f, false, 0.05f));
        for (int i = 0; i < numSteps; ++i)
        {
            const bool beat = i % 4 == 0;
            g.setColour (beat ? col::inkSoft : col::inkFaint);
            g.drawText (juce::String (i + 1), cellX (i), 4, cellW, 14, juce::Justification::centred);
        }
        g.setColour (col::inkSoft);
        g.drawText ("STEMPEL", 8, 4, headerW, 14, juce::Justification::centredLeft);
        g.drawText ("FARBE", inkX() - 4, 4, 52, 14, juce::Justification::centred);

        for (int t = 0; t < numTracks; ++t)
        {
            const int y = rulerH + t * rowH;
            auto& tv = proc.view[(size_t) t];
            const int material = (int) s.getRawParameterValue (tp (t, tid::material))->load();
            const int len = (int) s.getRawParameterValue (tp (t, tid::length))->load();
            const bool mute = s.getRawParameterValue (tp (t, tid::mute))->load() > 0.5f;
            const bool sel = t == selected;
            const int pos = tv.pos.load();

            if (sel)
            {
                g.setColour (col::paperDk.withAlpha (0.55f));
                g.fillRoundedRectangle (2.0f, (float) y + 1.0f, (float) getWidth() - 4.0f, (float) rowH - 2.0f, 4.0f);
                brushStroke (g, 4.0f, 4.0f + 3.0f, (float) y + 8.0f, 3.0f, col::seal, 3);
                g.setColour (col::seal);
                g.fillRect (2.0f, (float) y + 6.0f, 3.0f, (float) rowH - 12.0f);
            }
            // row line
            brushStroke (g, 8.0f, (float) getWidth() - 8.0f, (float) (y + rowH) - 0.5f, 0.8f, col::inkFaint.withAlpha (0.45f), 40 + t);

            // header: number + material
            const auto hot = headerArea (t).contains (getMouseXYRelative()) && isMouseOver();
            g.setColour (mute ? col::inkFaint : (sel ? col::seal : col::ink));
            g.setFont (font (22.0f, true));
            g.drawText (juce::String (t + 1), 12, y + 6, 28, 26, juce::Justification::centredLeft);
            g.setFont (font (12.5f, sel || hot, 0.03f));
            g.setColour (mute ? col::inkFaint : col::ink);
            g.drawText (materialNames()[material], 40, y + 8, headerW - 40, 16, juce::Justification::centredLeft);
            g.setFont (font (10.0f, false, 0.03f));
            g.setColour (col::inkSoft);
            const auto stampName = stampNames()[(int) s.getRawParameterValue (tp (t, tid::stamp))->load()];
            g.drawText (mute ? juce::String ("stumm") : stampName.dropLastCharacters (7).toLowerCase() + ", " + juce::String (len),
                        40, y + 24, headerW - 40, 14, juce::Justification::centredLeft);
            // the voice sounds: a small drop
            const float hitAge = (float) (now - hitAt[(size_t) t]);
            if (hitAge < 220.0f && ! tv.dropped[(size_t) juce::jlimit (0, numSteps - 1, hitStep[(size_t) t])].load())
            {
                g.setColour (col::seal.withAlpha (1.0f - hitAge / 220.0f));
                g.fillEllipse (14.0f, (float) y + 37.0f, 6.0f, 6.0f);
            }

            // restamp: the stamp icon
            {
                const float ra = (float) (now - restampAt[(size_t) t]);
                const float press = ra < 260.0f ? std::sin (ra / 260.0f * juce::MathConstants<float>::pi) : 0.0f;
                const auto r = stampArea (t).toFloat();
                const bool over = r.contains (getMouseXYRelative().toFloat()) && isMouseOver();
                if (ra < 600.0f)
                {
                    g.setColour (col::seal.withAlpha (0.25f * (1.0f - ra / 600.0f)));
                    g.fillEllipse (r.expanded (4.0f));
                }
                drawStampIcon (g, r.reduced (5.0f, 6.0f), over ? col::seal : col::inkSoft, press);
            }

            // cells
            for (int i = 0; i < numSteps; ++i)
            {
                const auto c = cellArea (t, i).toFloat();
                const bool inLen = i < len;
                const auto v = proc.getStep (pat, t, i);
                if (! inLen)
                {
                    g.setColour (col::inkFaint.withAlpha (0.18f));
                    for (float d = -c.getHeight(); d < c.getWidth(); d += 6.0f)
                        g.drawLine (c.getX() + juce::jmax (0.0f, d), c.getY() + juce::jmax (0.0f, -d),
                                    c.getX() + juce::jmin (c.getWidth(), d + c.getHeight()), c.getY() + juce::jmin (c.getHeight(), c.getWidth() - d), 0.7f);
                }
                else
                {
                    g.setColour ((i % 4 == 0 ? col::inkSoft : col::inkFaint).withAlpha (i % 4 == 0 ? 0.35f : 0.28f));
                    g.drawRoundedRectangle (c.reduced (3.5f), 2.0f, 0.8f);
                }
                if (pos == i && proc.playing.load())
                {
                    g.setColour (col::green.withAlpha (0.16f));
                    g.fillRoundedRectangle (c.reduced (2.0f), 3.0f);
                    brushStroke (g, c.getX() + 5.0f, c.getRight() - 5.0f, c.getBottom() - 2.0f, 2.2f, col::green, i + t * 16);
                }
                if (v == 0) continue;

                const float printed = tv.printed[(size_t) i].load();
                const bool dropped = tv.dropped[(size_t) i].load();
                float level = dropped ? printed * 0.22f : printed;
                if (mute) level *= 0.35f;
                const int q = juce::roundToInt (juce::jlimit (0.0f, 1.0f, level) * (float) (SealArt::levels - 1));
                if (q <= 0 && ! dropped)
                {
                    g.setColour (col::seal.withAlpha (0.25f));
                    g.drawRoundedRectangle (c.reduced (10.0f), 2.0f, 0.8f);   // an empty print: only a trace where it should be
                    continue;
                }
                const auto& img = seals.get (material, t, q);
                float size = (v == 2 ? 0.95f : 0.8f) * c.getWidth();
                // pressed down a moment ago
                const float ha = (float) (now - hitAt[(size_t) t]);
                if (hitStep[(size_t) t] == i && ha < 160.0f) size *= 1.0f + 0.12f * (1.0f - ha / 160.0f);
                const int k = t * 16 + i;
                const float rot = (jitter (k, 77) - 0.5f) * 0.12f;
                const float dx = (jitter (k, 78) - 0.5f) * 2.0f, dy = (jitter (k, 79) - 0.5f) * 2.0f;
                const auto ctr = c.getCentre() + juce::Point<float> (dx, dy);
                const float sc = size / (float) SealArt::S;
                g.drawImageTransformed (img, juce::AffineTransform::translation (-SealArt::S * 0.5f, -SealArt::S * 0.5f)
                                                 .scaled (sc).rotated (rot).translated (ctr.x, ctr.y));
                if (v == 2)
                {
                    g.setColour (col::sealDeep.withAlpha (0.35f + 0.5f * level));
                    g.fillEllipse (c.getRight() - 7.0f, c.getY() + 3.0f, 4.0f, 4.0f);   // accent: a small extra dot
                }
            }

            // the ink left on the stamp
            {
                const auto r = inkArea (t).toFloat();
                const float inkLeft = juce::jlimit (0.0f, 1.0f, tv.ink.load());
                g.setColour (col::inkFaint.withAlpha (0.5f));
                g.drawRoundedRectangle (r, 4.0f, 1.0f);
                auto fill = r.reduced (2.5f);
                fill = fill.removeFromBottom (fill.getHeight() * inkLeft);
                g.setColour (col::seal.withAlpha (0.25f + 0.65f * inkLeft));
                g.fillRoundedRectangle (fill, 2.5f);
                g.setColour (col::inkSoft);
                g.setFont (font (9.5f, false));
                g.drawText (juce::String (juce::roundToInt (inkLeft * 100.0f)) + "%", r.withY (r.getBottom() + 1.0f).withHeight (11.0f).toNearestInt(),
                            juce::Justification::centred);
            }
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto p = e.getPosition();
        for (int t = 0; t < numTracks; ++t)
        {
            if (stampArea (t).contains (p) || inkArea (t).expanded (2, 6).contains (p)) { proc.restamp (t); return; }
            if (headerArea (t).contains (p))
            {
                select (t);
                if (e.getNumberOfClicks() > 1) proc.audition (t);
                return;
            }
            for (int i = 0; i < numSteps; ++i)
                if (cellArea (t, i).contains (p))
                {
                    const int pat = proc.getActivePattern();
                    const auto v = proc.getStep (pat, t, i);
                    const bool alt = e.mods.isPopupMenu() || e.mods.isShiftDown() || e.mods.isAltDown();
                    if (alt) paintValue = v == 2 ? 1 : 2;
                    else paintValue = v == 0 ? 1 : 0;
                    proc.setStep (pat, t, i, (juce::uint8) paintValue);
                    paintRow = t;
                    select (t);
                    return;
                }
        }
        paintRow = -1;
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (paintRow < 0) return;
        const auto p = e.getPosition();
        for (int i = 0; i < numSteps; ++i)
            if (cellArea (paintRow, i).withHeight (rowH * 3).withY (cellArea (paintRow, i).getY() - rowH).contains (p))
                if (proc.getStep (proc.getActivePattern(), paintRow, i) != paintValue)
                    proc.setStep (proc.getActivePattern(), paintRow, i, (juce::uint8) paintValue);
    }
    void mouseUp (const juce::MouseEvent&) override { paintRow = -1; }

    juce::String getTooltip() override
    {
        const auto p = getMouseXYRelative();
        for (int t = 0; t < numTracks; ++t)
        {
            if (stampArea (t).contains (p)) return U ("Nachstempeln: den Stempel neu in die Farbe drücken");
            if (inkArea (t).expanded (2, 6).contains (p)) return U ("Farbe am Stempel. Klick = nachstempeln");
            if (headerArea (t).contains (p)) return U ("Spur wählen (rechts bearbeiten). Doppelklick = vorhören");
        }
        if (p.x >= cellX0 && p.x < inkX() - 10 && p.y > rulerH)
            return U ("Klick = stempeln / entfernen · Ziehen = mehrere · Rechtsklick oder Shift = Akzent");
        return {};
    }

private:
    void select (int t) { selected = t; if (onSelect) onSelect (t); repaint(); }
    static juce::Rectangle<int> headerArea (int t) { return { 6, rulerH + t * rowH + 2, headerW - 6, rowH - 4 }; }
    static juce::Rectangle<int> stampArea (int t) { return { headerW, rulerH + t * rowH + 6, stampW, rowH - 12 }; }
    static juce::Rectangle<int> cellArea (int t, int s) { return { cellX (s), rulerH + t * rowH + (rowH - cellW) / 2, cellW, cellW }; }
    static juce::Rectangle<int> inkArea (int t) { return { inkX() + 8, rulerH + t * rowH + 8, 28, rowH - 26 }; }

    Processor& proc;
    SealArt seals;
    juce::Image background;
    std::array<int, numTracks> seenRestamps {}, seenHits {}, hitStep {};
    std::array<double, numTracks> restampAt {}, hitAt {};
    int paintRow = -1, paintValue = 1;
};

// ---------------------------------------------------------------------------- pattern slots 1..8
class PatternSlots : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit PatternSlots (Processor& p) : proc (p)
    {
        setTooltip (U ("Muster 1-8 (wechselt beim nächsten Takt). Rechtsklick: leeren / kopieren. MIDI: C3-G3 oder Program Change"));
    }
    void paint (juce::Graphics& g) override
    {
        const int act = proc.getActivePattern(), req = proc.getRequestedPattern();
        const bool blink = (juce::Time::getMillisecondCounter() / 250) % 2 == 0;
        for (int i = 0; i < numPatterns; ++i)
        {
            const auto r = slot (i).toFloat();
            bool any = false;
            for (int t = 0; t < numTracks && ! any; ++t) for (int s = 0; s < numSteps && ! any; ++s) any = proc.getStep (i, t, s) != 0;
            if (i == act)
            {
                g.setColour (col::green);
                g.fillRoundedRectangle (r, 4.0f);
            }
            else if (i == req && blink)
            {
                g.setColour (col::seal.withAlpha (0.25f));
                g.fillRoundedRectangle (r, 4.0f);
            }
            g.setColour (i == act ? col::green : (any ? col::inkSoft : col::inkFaint));
            g.drawRoundedRectangle (r, 4.0f, i == req && i != act ? 2.0f : 1.0f);
            g.setColour (i == act ? col::paper : (any ? col::ink : col::inkFaint));
            g.setFont (font (14.0f, true));
            g.drawText (juce::String (i + 1), r.toNearestInt(), juce::Justification::centred);
            if (any && i != act)
            {
                g.setColour (col::seal.withAlpha (0.8f));
                g.fillRect (r.getRight() - 7.0f, r.getY() + 4.0f, 3.0f, 3.0f);
            }
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < numPatterns; ++i)
            if (slot (i).contains (e.getPosition()))
            {
                if (! e.mods.isPopupMenu()) { proc.requestPattern (i); return; }
                juce::PopupMenu m;
                m.addSectionHeader ("Muster " + juce::String (i + 1));
                m.addItem (1, "Leeren");
                m.addItem (2, "Aktuelles Muster (" + juce::String (proc.getActivePattern() + 1) + ") hierher kopieren", i != proc.getActivePattern());
                m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [this, i] (int r)
                {
                    if (r == 1) proc.clearPattern (i);
                    if (r == 2) proc.copyPattern (proc.getActivePattern(), i);
                });
                return;
            }
    }
private:
    juce::Rectangle<int> slot (int i) const
    {
        const int w = juce::jmin (34, (getWidth() - 7 * 5) / numPatterns);
        return { i * (w + 5), 0, w, getHeight() };
    }
    Processor& proc;
};

// ---------------------------------------------------------------------------- a big seal-red button
class SealButton : public juce::Button
{
public:
    explicit SealButton (const juce::String& t) : juce::Button (t) {}
    float flash = 0.0f;
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour ((down ? col::sealDeep : col::seal).withAlpha (over ? 1.0f : 0.92f));
        g.fillRoundedRectangle (r, 4.0f);
        if (flash > 0.01f) { g.setColour (juce::Colours::white.withAlpha (0.35f * flash)); g.fillRoundedRectangle (r, 4.0f); }
        g.setColour (col::paper.withAlpha (0.85f));
        g.drawRoundedRectangle (r.reduced (3.0f), 2.5f, 1.0f);
        drawStampIcon (g, r.withWidth (r.getHeight()).reduced (5.0f).translated (6.0f, 0.0f), col::paper, down ? 0.6f : 0.0f);
        g.setFont (font (juce::jmin (13.5f, r.getHeight() * 0.42f), true, 0.12f));
        g.drawText (getButtonText(), r.withTrimmedLeft (r.getHeight() + 6.0f).toNearestInt(), juce::Justification::centredLeft);
    }
};
}
