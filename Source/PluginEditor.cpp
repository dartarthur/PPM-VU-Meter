#include "PluginEditor.h"
#include "FontData.h"
#include <cmath>

namespace
{
    using juce::Colour;
    using juce::Rectangle;

    // ------------------------------------------------------------------ layout (px)
    constexpr int kW = 720, kH = 466;

    const Rectangle<float> kRailL { 0, 0, 34, 466 };
    const Rectangle<float> kRailR { 686, 0, 34, 466 };

    const Rectangle<float> kVuPanel   { 44, 14, 286, 404 };
    const Rectangle<float> kPpmPanel  { 336, 14, 152, 404 };
    const Rectangle<float> kGainPanel { 494, 14, 182, 404 };
    const Rectangle<float> kFooter    { 44, 428, 632, 28 };

    // VU
    const Rectangle<float> kVuHousing { 55, 52, 264, 164 };
    const Rectangle<float> kVuFace    { 65, 62, 244, 144 };
    constexpr float kVuScale = 244.0f / 200.0f;
    const juce::Point<float> kVuPivot { 65 + 100 * kVuScale, 62 + (150 - 22) * kVuScale };

    const Rectangle<float> kAutoBtn    { 54, 306, 126, 52 };
    const Rectangle<float> kAutoAllBtn { 194, 306, 126, 52 };
    const Rectangle<float> kNameBox    { 54, 370, 266, 36 };
    const Rectangle<float> kStatusRow  { 132, 284, 188, 18 };

    // PPM
    constexpr float kBarX = 384, kBarY = 56, kBarW = 32, kBarH = 270;
    const Rectangle<float> kBarFrame { 380, 52, 40, 278 };
    const Rectangle<float> kPpmBox    { 341, 336, 56, 44 };
    const Rectangle<float> kPpmMaxBox { 401, 336, 56, 44 };
    const juce::Point<float> kResetPpmCentre  { 473.5f, 358.0f };   // round "Reset All" next to PPM Max
    const juce::Point<float> kResetGainCentre { 640.5f, 358.0f };   // round "Reset All" next to the gain readout
    constexpr float kRoundR = 8.5f;
    Rectangle<float> roundHit (juce::Point<float> c) { return Rectangle<float> (c.x - 12, c.y - 12, 24, 24); }

    // Gain (-12 .. +12 dB)
    const Rectangle<float> kFaderArea { 494, 44, 182, 292 };
    constexpr float kCapW = 46, kCapH = 66, kCyTop = 89, kCyBot = 293;   // cap centre at +12 / -12
    constexpr float kSlotCx = 560;
    const Rectangle<float> kGainBox { 520, 336, 100, 44 };

    // ------------------------------------------------------------------ colours
    const Colour kAmber    { 0xffffa31a };
    const Colour kRedText  { 0xffff5a4d };
    const Colour kGreyText { 0xff9a9da3 };
    const Colour kLight    { 0xffd9dbdf };

    // ------------------------------------------------------------------ fonts
    juce::Typeface::Ptr typeface (bool semiBold)
    {
        static juce::Typeface::Ptr medium = juce::Typeface::createSystemTypefaceFor (FontData::BarlowCondensedMedium_ttf,
                                                                                    (size_t) FontData::BarlowCondensedMedium_ttfSize);
        static juce::Typeface::Ptr semi   = juce::Typeface::createSystemTypefaceFor (FontData::BarlowCondensedSemiBold_ttf,
                                                                                    (size_t) FontData::BarlowCondensedSemiBold_ttfSize);
        return semiBold ? semi : medium;
    }

    juce::Font font (float height, bool semiBold = true, float kerning = 0.0f)
    {
        auto tf = typeface (semiBold);
        juce::Font f = tf != nullptr ? juce::Font (juce::FontOptions (tf)) : juce::Font (juce::FontOptions());
        f = f.withHeight (height);
        if (kerning != 0.0f)
            f = f.withExtraKerningFactor (kerning);
        return f;
    }

    void txt (juce::Graphics& g, const juce::String& s, Rectangle<float> r, const juce::Font& f, Colour c,
              juce::Justification j = juce::Justification::centred)
    {
        g.setFont (f);
        g.setColour (c);
        g.drawText (s, r, j, false);
    }

    const juce::String kMinus = juce::String::fromUTF8 ("\xE2\x88\x92");

    juce::String signedInt (int v)
    {
        if (v == 0) return "0";
        return (v > 0 ? "+" : kMinus) + juce::String (std::abs (v));
    }

    juce::String fmtDb (float v)
    {
        if (v < -60.0f)
            return kMinus + juce::String::fromUTF8 ("\xE2\x88\x9E");   // minus infinity
        return (v >= 0.0f ? "+" : kMinus) + juce::String (std::abs (v), 1);
    }

    // ------------------------------------------------------------------ PPM scale
    // fraction of the bar height (0 = top, +18 dBu) for a level in dBu
    float ppmFrac (float db)
    {
        static const float pts[][2] = { { 18, 0.0f }, { 16, 0.055f }, { 12, 0.14f }, { 8, 0.228f }, { 4, 0.317f },
                                        { 0, 0.405f }, { -4, 0.49f }, { -8, 0.572f }, { -12, 0.65f }, { -16, 0.724f },
                                        { -20, 0.797f }, { -24, 0.864f }, { -28, 0.927f }, { -32, 0.99f }, { -33.2f, 1.0f } };
        constexpr int n = (int) (sizeof (pts) / sizeof (pts[0]));
        if (db >= pts[0][0])     return 0.0f;
        if (db <= pts[n - 1][0]) return 1.0f;
        for (int i = 0; i < n - 1; ++i)
            if (db <= pts[i][0] && db >= pts[i + 1][0])
                return pts[i][1] + (pts[i][0] - db) / (pts[i][0] - pts[i + 1][0]) * (pts[i + 1][1] - pts[i][1]);
        return 1.0f;
    }

    float ppmY (float db) { return kBarY + ppmFrac (db) * kBarH; }

    float gainToCy (float gainDb)
    {
        return kCyBot - (gainDb + Calib::gainRangeDb) / (2.0f * Calib::gainRangeDb) * (kCyBot - kCyTop);
    }

    // ------------------------------------------------------------------ drawing helpers
    juce::Image brushed (int w, int h, Colour edge, Colour mid, float streak, int seed)
    {
        juce::Image img (juce::Image::RGB, w, h, false);
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
        juce::Random rnd (seed);
        std::vector<float> col ((size_t) w);
        for (auto& c : col)
            c = (rnd.nextFloat() - 0.5f) * streak;
        for (int y = 0; y < h; ++y)
        {
            for (int x = 0; x < w; ++x)
            {
                const float t = w > 1 ? (float) x / (float) (w - 1) : 0.0f;
                const float k = 1.0f - std::abs (2.0f * t - 1.0f);
                const auto base = edge.interpolatedWith (mid, k);
                const float n = col[(size_t) x] + (rnd.nextFloat() - 0.5f) * streak * 0.3f;
                bd.setPixelColour (x, y, base.withMultipliedBrightness (juce::jmax (0.0f, 1.0f + n)));
            }
        }
        return img;
    }

    void screw (juce::Graphics& g, juce::Point<float> c, float r, float rot)
    {
        juce::ColourGradient cg (Colour (0xffb9bec6), c.x - r * 0.3f, c.y - r * 0.4f, Colour (0xff2b2e34), c.x + r, c.y + r, true);
        g.setGradientFill (cg);
        g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
        g.setColour (juce::Colours::black.withAlpha (0.85f));
        g.drawEllipse (c.x - r, c.y - r, r * 2, r * 2, 1.0f);
        const auto a = juce::degreesToRadians (rot);
        const juce::Point<float> d { std::cos (a) * r * 0.72f, std::sin (a) * r * 0.72f };
        g.setColour (Colour (0xff0d0e10));
        g.drawLine (c.x - d.x, c.y - d.y, c.x + d.x, c.y + d.y, 1.8f);
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.drawLine (c.x - d.x, c.y - d.y + 1.2f, c.x + d.x, c.y + d.y + 1.2f, 0.8f);
    }

    void darkPanel (juce::Graphics& g, Rectangle<float> r)
    {
        juce::DropShadow (juce::Colours::black.withAlpha (0.6f), 10, { 0, 4 }).drawForRectangle (g, r.toNearestInt());
        juce::ColourGradient cg (Colour (0xff202124), 0, r.getY(), Colour (0xff111214), 0, r.getBottom(), false);
        cg.addColour (0.10, Colour (0xff1a1b1e));
        g.setGradientFill (cg);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (juce::Colours::black);
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
        g.setColour (Colour (0xff2e3034));
        g.drawRoundedRectangle (r.reduced (1.5f), 3.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawLine (r.getX() + 5, r.getY() + 2.5f, r.getRight() - 5, r.getY() + 2.5f);
    }

    void display (juce::Graphics& g, Rectangle<float> r)
    {
        juce::ColourGradient cg (Colour (0xff050506), 0, r.getY(), Colour (0xff0d0e10), 0, r.getBottom(), false);
        g.setGradientFill (cg);
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (Colour (0xff3a3c40));
        g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawLine (r.getX() + 2, r.getY() + 1.5f, r.getRight() - 2, r.getY() + 1.5f);
    }

    juce::Point<float> polar (juce::Point<float> c, float angleDeg, float r)
    {
        const float a = juce::degreesToRadians (angleDeg);
        return { c.x + std::sin (a) * r, c.y - std::cos (a) * r };
    }

    // needle angle for a level in dB relative to 0 VU (matches the scale artwork)
    float vuAngle (float db)
    {
        return -45.0f + 90.0f * std::pow (10.0f, db / 20.0f) / 1.4125f;
    }

    class NoAutoFocusTraverser : public juce::FocusTraverser
    {
    public:
        juce::Component* getDefaultComponent (juce::Component*) override { return nullptr; }
    };
}

// ============================================================================ static layer

class PpmVuEditor::Background : public juce::Component
{
public:
    Background()
    {
        setInterceptsMouseClicks (false, false);
        setBufferedToImage (true);
        setOpaque (true);
    }

    void paint (juce::Graphics& g) override
    {
        {
            juce::ColourGradient cg (Colour (0xff1a1b1e), kW * 0.5f, 0, Colour (0xff09090a), kW * 0.5f, (float) kH, true);
            g.setGradientFill (cg);
            g.fillRect (0, 0, kW, kH);
        }
        drawRails (g);
        drawVuPanel (g);
        drawPpmPanel (g);
        drawGainPanel (g);
        drawFooter (g);
    }

private:
    static void drawRails (juce::Graphics& g)
    {
        for (int side = 0; side < 2; ++side)
        {
            const auto r = side == 0 ? kRailL : kRailR;
            auto img = brushed ((int) r.getWidth(), (int) r.getHeight(), Colour (0xff1c1d20), Colour (0xff55575c), 0.22f, 11 + side);
            g.drawImageAt (img, (int) r.getX(), (int) r.getY());
            g.setColour (juce::Colours::black);
            g.fillRect (side == 0 ? r.getRight() - 1.0f : r.getX(), 0.0f, 1.0f, r.getHeight());
            g.setColour (juce::Colours::white.withAlpha (0.12f));
            g.fillRect (side == 0 ? r.getRight() - 2.0f : r.getX() + 1.0f, 0.0f, 1.0f, r.getHeight());
            screw (g, { r.getCentreX(), 21.0f }, 8.5f, side == 0 ? 35.0f : -30.0f);
            screw (g, { r.getCentreX(), (float) kH - 21.0f }, 8.5f, side == 0 ? -20.0f : 15.0f);
        }
    }

    static void drawVuFace (juce::Graphics& g)
    {
        const float s = kVuScale;
        const auto face = kVuFace;
        const auto c = kVuPivot;

        g.saveState();
        g.reduceClipRegion (face.toNearestInt());

        // backlit paper
        {
            juce::ColourGradient cg (Colour (0xfffff7c8), c.x, face.getBottom() - 12, Colour (0xffdcbd62),
                                     c.x + face.getWidth() * 0.62f, face.getBottom() - 12, true);
            cg.addColour (0.55, Colour (0xfff3de95));
            g.setGradientFill (cg);
            g.fillRect (face);
            juce::ColourGradient top (Colour (0x70281a06), 0, face.getY(), Colour (0x00281a06), 0, face.getY() + 34, false);
            g.setGradientFill (top);
            g.fillRect (face);
            juce::ColourGradient lft (Colour (0x55281a06), face.getX(), 0, Colour (0x00281a06), face.getX() + 30, 0, false);
            g.setGradientFill (lft);
            g.fillRect (face);
            juce::ColourGradient rgt (Colour (0x55281a06), face.getRight(), 0, Colour (0x00281a06), face.getRight() - 30, 0, false);
            g.setGradientFill (rgt);
            g.fillRect (face);
        }

        const Colour ink (0xff231c10), red (0xffc9271c);
        const float arcR = 90.0f * s;

        struct Mark { float db; const char* label; };
        static const Mark majors[] = { { -20, "-20" }, { -10, "-10" }, { -7, "-7" }, { -5, "-5" }, { -3, "-3" },
                                       { -1, "-1" }, { 0, "0" }, { 1, "+1" }, { 2, "+2" }, { 3, "+3" } };
        constexpr int nMajor = (int) (sizeof (majors) / sizeof (majors[0]));

        // arcs
        {
            juce::Path black;
            black.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, juce::degreesToRadians (vuAngle (-20.0f)),
                                 juce::degreesToRadians (vuAngle (0.0f)), true);
            g.setColour (ink);
            g.strokePath (black, juce::PathStrokeType (1.3f * s));

            juce::Path redArc;
            redArc.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, juce::degreesToRadians (vuAngle (0.0f)),
                                  juce::degreesToRadians (vuAngle (3.0f)), true);
            g.setColour (red);
            g.strokePath (redArc, juce::PathStrokeType (5.0f * s));
        }

        // minor ticks halfway between the numbers, then the numbers
        for (int i = 0; i < nMajor - 1; ++i)
        {
            const float a = 0.5f * (vuAngle (majors[i].db) + vuAngle (majors[i + 1].db));
            g.setColour (majors[i].db >= 0.0f ? red : ink);
            g.drawLine ({ polar (c, a, arcR), polar (c, a, arcR + 5.0f * s) }, 1.0f * s);
        }
        for (auto& m : majors)
        {
            const float a = vuAngle (m.db);
            const bool isRed = m.db >= 0.0f;
            g.setColour (isRed ? red : ink);
            g.drawLine ({ polar (c, a, arcR), polar (c, a, arcR + 9.0f * s) }, 1.4f * s);

            const auto p = polar (c, a, arcR + 20.0f * s);
            auto label = juce::String (m.label).replace ("-", kMinus);
            g.saveState();
            g.addTransform (juce::AffineTransform::rotation (juce::degreesToRadians (a), p.x, p.y));
            txt (g, label, Rectangle<float> (p.x - 16, p.y - 8, 32, 16), font (14), isRed ? red : ink);
            g.restoreState();
        }

        txt (g, "VU", Rectangle<float> (c.x - 30, c.y - 66 * s * 0.5f - 14, 60, 28), font (26), ink);

        // little screw in the corner
        {
            const juce::Point<float> sc { face.getX() + 12, face.getBottom() - 12 };
            juce::ColourGradient cg (Colour (0xffeae4d0), sc.x - 2, sc.y - 2, Colour (0xff6c6451), sc.x + 5, sc.y + 5, true);
            g.setGradientFill (cg);
            g.fillEllipse (sc.x - 5, sc.y - 5, 10, 10);
            g.setColour (Colour (0xff3a3220));
            g.drawLine (sc.x - 3, sc.y + 2, sc.x + 3, sc.y - 2, 1.0f);
        }
        g.restoreState();
    }

    static void drawVuPanel (juce::Graphics& g)
    {
        darkPanel (g, kVuPanel);

        // dark metal bezel
        {
            const auto h = kVuHousing;
            juce::DropShadow (juce::Colours::black.withAlpha (0.75f), 8, { 0, 4 }).drawForRectangle (g, h.toNearestInt());
            juce::ColourGradient outer (Colour (0xff7b7d82), h.getX(), h.getY(), Colour (0xff141517), h.getX(), h.getBottom(), false);
            outer.addColour (0.10, Colour (0xff45474b));
            outer.addColour (0.55, Colour (0xff222326));
            g.setGradientFill (outer);
            g.fillRoundedRectangle (h, 8.0f);
            g.setColour (juce::Colours::black);
            g.drawRoundedRectangle (h, 8.0f, 1.0f);

            const auto inner = h.reduced (4.0f);
            juce::ColourGradient dark (Colour (0xff060607), inner.getX(), inner.getY(), Colour (0xff1d1e21), inner.getRight(), inner.getBottom(), false);
            g.setGradientFill (dark);
            g.fillRoundedRectangle (inner, 6.0f);
            g.setColour (juce::Colours::white.withAlpha (0.22f));
            g.drawRoundedRectangle (inner.reduced (0.5f), 6.0f, 1.0f);
            g.setColour (juce::Colours::black);
            g.fillRect (kVuFace.expanded (2.0f));
        }
        drawVuFace (g);

        txt (g, juce::String::fromUTF8 ("0 VU = +4 dBu = \xE2\x88\x92" "14 dBFS"), { 44, 224, 286, 16 }, font (13, false), kGreyText);

        txt (g, "AUTO GAIN", { 54, 284, 90, 18 }, font (15, true, 0.06f), Colour (0xffc7c9cd), juce::Justification::centredLeft);

        display (g, kNameBox);
    }

    static void drawPpmPanel (juce::Graphics& g)
    {
        darkPanel (g, kPpmPanel);
        txt (g, "PPM", { 336, 18, 152, 30 }, font (18, true, 0.12f), Colour (0xffd0d2d6));

        // bar frame
        {
            juce::DropShadow (Colour (0x30ff9a1e), 12, { 0, 0 }).drawForRectangle (g, kBarFrame.toNearestInt());
            juce::ColourGradient cg (Colour (0xff4b4d52), 0, kBarFrame.getY(), Colour (0xff1c1d20), 0, kBarFrame.getBottom(), false);
            g.setGradientFill (cg);
            g.fillRoundedRectangle (kBarFrame, 4.0f);
            g.setColour (juce::Colours::black);
            g.drawRoundedRectangle (kBarFrame, 4.0f, 1.0f);
            g.setColour (Colour (0xff16150f));
            g.fillRect (kBarX, kBarY, kBarW, kBarH);
        }

        // PPM numbers 1..7 (4 dB steps, 4 = 0 dBu)
        for (int n = 1; n <= 7; ++n)
        {
            const float y = ppmY ((float) (4 * (n - 4)));
            txt (g, juce::String (n), { 344, y - 11, 28, 22 }, font (n == 4 ? 21.0f : 19.0f), n == 4 ? kAmber : Colour (0xffcfd1d5),
                 juce::Justification::centredRight);
        }

        // dBu numbers
        for (int db = 16; db >= -32; db -= 4)
        {
            Colour c = db >= 12 ? Colour (0xffff6b46) : db >= 4 ? Colour (0xffffae24) : Colour (0xffffd21f);
            txt (g, signedInt (db), { 426, ppmY ((float) db) - 9, 56, 18 }, font (15), c, juce::Justification::centredLeft);
        }

        // readouts
        display (g, kPpmBox);
        display (g, kPpmMaxBox);
        txt (g, "PPM", kPpmBox.withTrimmedLeft (7).withHeight (18), font (11.5f, true, 0.05f), kGreyText, juce::Justification::centredLeft);
        txt (g, "PPM MAX", kPpmMaxBox.withTrimmedLeft (7).withHeight (18), font (11.5f, true, 0.05f), kGreyText, juce::Justification::centredLeft);
        txt (g, juce::String::fromUTF8 ("dBu \xC2\xB7 double-click: reset peak"), { 336, 386, 152, 16 }, font (12, false), kGreyText);
    }

    static void drawGainPanel (juce::Graphics& g)
    {
        const auto r = kGainPanel;
        juce::DropShadow (juce::Colours::black.withAlpha (0.6f), 10, { 0, 4 }).drawForRectangle (g, r.toNearestInt());

        // brushed dark steel
        {
            auto img = brushed ((int) r.getWidth(), (int) r.getHeight(), Colour (0xff2c2d30), Colour (0xff6b6d72), 0.20f, 77);
            juce::Path rr;
            rr.addRoundedRectangle (r, 4.0f);
            g.saveState();
            g.reduceClipRegion (rr);
            g.drawImageAt (img, (int) r.getX(), (int) r.getY());

            juce::ColourGradient sheen (Colour (0x00ffffff), r.getX() + 0.25f * r.getWidth(), 0,
                                        Colour (0x00ffffff), r.getX() + 0.70f * r.getWidth(), 0, false);
            sheen.addColour (0.5, Colour (0x3dffffff));
            g.setGradientFill (sheen);
            g.fillRect (r);
            juce::ColourGradient top (Colour (0x40000000), 0, r.getY(), Colour (0x00000000), 0, r.getY() + 60, false);
            g.setGradientFill (top);
            g.fillRect (r);
            g.restoreState();

            g.setColour (juce::Colours::black);
            g.drawRoundedRectangle (r, 4.0f, 1.0f);
            g.setColour (juce::Colours::white.withAlpha (0.22f));
            g.drawRoundedRectangle (r.reduced (1.5f), 3.0f, 1.0f);
        }

        for (auto p : { juce::Point<float> { r.getX() + 13, r.getY() + 13 }, { r.getRight() - 13, r.getY() + 13 },
                        { r.getX() + 13, r.getBottom() - 13 }, { r.getRight() - 13, r.getBottom() - 13 } })
            screw (g, p, 5.0f, 40.0f + p.x);

        txt (g, "GAIN", { 494, 18, 182, 30 }, font (18, true, 0.12f), Colour (0xffe6e8eb));

        // slot
        {
            const Rectangle<float> slot (kSlotCx - 6, kBarY, 12, kBarH);
            g.setColour (Colour (0x55ffffff));
            g.fillRoundedRectangle (slot.expanded (3.5f), 7.0f);
            g.setColour (Colour (0xff17181a));
            g.fillRoundedRectangle (slot.expanded (2.0f), 6.0f);
            juce::ColourGradient cg (Colour (0xff000000), slot.getX(), 0, Colour (0xff000000), slot.getRight(), 0, false);
            cg.addColour (0.5, Colour (0xff2a2c30));
            g.setGradientFill (cg);
            g.fillRoundedRectangle (slot, 5.0f);
        }

        // ticks and numbers
        for (int gdb = 12; gdb >= -12; gdb -= 3)
        {
            const float y = gainToCy ((float) gdb);
            const bool zero = gdb == 0;
            g.setColour (Colour (0xff101113));
            g.fillRect (598.0f, y - 1.0f, zero ? 14.0f : 9.0f, zero ? 2.0f : 1.5f);
            g.setColour (juce::Colours::white.withAlpha (0.3f));
            g.fillRect (598.0f, y + 0.8f, zero ? 14.0f : 9.0f, 1.0f);
            txt (g, signedInt (gdb), { 618, y - 10, 52, 20 }, font (zero ? 19.0f : 17.0f), Colour (0xff0e0f10).withAlpha (0.8f), juce::Justification::centredLeft);
            txt (g, signedInt (gdb), { 617, y - 11, 52, 20 }, font (zero ? 19.0f : 17.0f), Colour (0xfff0f1f3), juce::Justification::centredLeft);
        }

        display (g, kGainBox);
        txt (g, "GAIN", kGainBox.withTrimmedLeft (8).withHeight (18), font (11.5f, true, 0.05f), kGreyText, juce::Justification::centredLeft);
        txt (g, "dB", kGainBox.withTrimmedRight (8).withHeight (18), font (11.5f, true, 0.05f), kGreyText, juce::Justification::centredRight);
        txt (g, "double-click: 0 dB", { 494, 386, 182, 16 }, font (12, false), Colour (0xffc7c9cd));
    }

    static void drawFooter (juce::Graphics& g)
    {
        juce::ColourGradient cg (Colour (0xff1d1e21), 0, kFooter.getY(), Colour (0xff0c0c0e), 0, kFooter.getBottom(), false);
        g.setGradientFill (cg);
        g.fillRoundedRectangle (kFooter, 3.0f);
        g.setColour (juce::Colours::black);
        g.drawRoundedRectangle (kFooter, 3.0f, 1.0f);
        g.setColour (Colour (0xff2e3034));
        g.drawRoundedRectangle (kFooter.reduced (1.5f), 2.0f, 1.0f);

        txt (g, juce::String::fromUTF8 ("IEC 60268-10 TYPE IIa  \xC2\xB7  0 dBu = \xE2\x88\x92" "18 dBFS  \xC2\xB7  +16 dBu = \xE2\x88\x92" "2 dBFS"),
             kFooter.withTrimmedLeft (16), font (13, false, 0.03f), kGreyText, juce::Justification::centredLeft);
        txt (g, "VST3", kFooter.withTrimmedRight (16), font (13, true, 0.08f), kGreyText, juce::Justification::centredRight);
    }
};

// ============================================================================ live layer

class PpmVuEditor::Live : public juce::Component,
                          public juce::TooltipClient
{
public:
    explicit Live (PpmVuProcessor& p) : proc (p)
    {
        setOpaque (false);
    }

    void tick()
    {
        if (flashAuto > 0) --flashAuto;
        if (flashAll > 0)  --flashAll;
        if (flashResetPpm > 0)  --flashResetPpm;
        if (flashResetGain > 0) --flashResetGain;
        if (statusTicks > 0 && --statusTicks == 0) status = {};
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const float gain   = proc.getGainDb();
        const float pre    = proc.getPpmPreDbu();
        const float maxPre = proc.getMaxPreDbu();
        const float level  = pre    < -100.0f ? -200.0f : pre + gain;
        const float peak   = maxPre < -100.0f ? -200.0f : maxPre + gain;

        drawVuNeedle (g, gain);
        drawPpmBar (g, level, peak);

        const auto val = [&g] (Rectangle<float> box, float v)
        {
            txt (g, fmtDb (v), box.withTrimmedTop (14).withTrimmedRight (6), font (22), v > 16.05f ? kRedText : kAmber,
                 juce::Justification::centredRight);
        };
        val (kPpmBox, level);
        val (kPpmMaxBox, peak);
        txt (g, fmtDb (gain), kGainBox.withTrimmedTop (14).withTrimmedRight (9), font (22), kAmber, juce::Justification::centredRight);

        drawRoundButton (g, kResetPpmCentre, flashResetPpm > 0);
        drawRoundButton (g, kResetGainCentre, flashResetGain > 0);

        drawFader (g, gain);
        drawAutoButton (g, kAutoBtn, "AUTO", flashAuto > 0);
        drawAutoButton (g, kAutoAllBtn, "AUTO ALL", flashAll > 0);

        if (status.isEmpty())
        {
            g.setColour (Colour (0xff3b3d41));
            g.fillRect (kStatusRow.getX(), kStatusRow.getCentreY(), kStatusRow.getWidth(), 1.0f);
        }
        else
        {
            txt (g, status, kStatusRow, font (14), kAmber, juce::Justification::centredRight);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        juce::Component::unfocusAllComponents();   // a click anywhere but the name field leaves it

        const auto p = e.position;
        if (roundHit (kResetPpmCentre).contains (p))
        {
            flashResetPpm = 18;
            const int n = PpmVuProcessor::resetMaxAll();
            setStatus ("PPM Max reset on " + juce::String (n) + (n == 1 ? " track" : " tracks"));
        }
        else if (roundHit (kResetGainCentre).contains (p))
        {
            flashResetGain = 18;
            const int n = PpmVuProcessor::resetGainAll();
            setStatus ("Gain reset to 0 dB on " + juce::String (n) + (n == 1 ? " track" : " tracks"));
        }
        else if (kAutoBtn.contains (p))
        {
            flashAuto = 18;
            const float need = Calib::autoTargetDbu - proc.getMaxPreDbu();
            if (! proc.autoGain())
                setStatus ("No signal yet - play audio first");
            else if (std::abs (need) > Calib::gainRangeDb + 0.05f)
                setStatus ("Limit reached: " + fmtDb (proc.getGainDb()) + " dB");
            else
                setStatus ("Gain set to " + fmtDb (proc.getGainDb()) + " dB");
        }
        else if (kAutoAllBtn.contains (p))
        {
            flashAll = 18;
            const int n = PpmVuProcessor::autoGainAll();
            setStatus (n > 0 ? "Auto set on " + juce::String (n) + (n == 1 ? " track" : " tracks")
                             : "No signal yet - play audio first");
        }
        else if (kFaderArea.contains (p))
        {
            draggingFader = true;
            gainFromY (p.y);
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (draggingFader)
            gainFromY (e.position.y);
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        draggingFader = false;
        repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const auto p = e.position;
        if (kFaderArea.contains (p))
            proc.resetGain();
        else if (kPpmMaxBox.contains (p) || kPpmBox.contains (p) || kBarFrame.contains (p))
            proc.resetMax();
    }

    juce::MouseCursor getMouseCursor() override
    {
        const auto p = getMouseXYRelative().toFloat();
        if (kFaderArea.contains (p))
            return juce::MouseCursor::UpDownResizeCursor;
        if (kAutoBtn.contains (p) || kAutoAllBtn.contains (p)
            || roundHit (kResetPpmCentre).contains (p) || roundHit (kResetGainCentre).contains (p))
            return juce::MouseCursor::PointingHandCursor;
        return juce::MouseCursor::NormalCursor;
    }

    juce::String getTooltip() override
    {
        const auto p = getMouseXYRelative().toFloat();
        if (roundHit (kResetPpmCentre).contains (p))  return "Reset PPM Max on all tracks";
        if (roundHit (kResetGainCentre).contains (p)) return "Reset Gain to 0 dB on all tracks";
        return {};
    }

private:
    void setStatus (const juce::String& s) { status = s; statusTicks = 90; }

    void gainFromY (float y)
    {
        const float f = juce::jlimit (0.0f, 1.0f, (kCyBot - y) / (kCyBot - kCyTop));
        const float g = std::round ((-Calib::gainRangeDb + f * 2.0f * Calib::gainRangeDb) * 10.0f) / 10.0f;
        if (std::abs (g - proc.getGainDb()) > 0.001f)
            proc.setGainDb (g);
    }

    void drawVuNeedle (juce::Graphics& g, float gain) const
    {
        const float s = kVuScale;
        const float pre = proc.getVuPreDbu();
        const float vuDb = pre < -100.0f ? -100.0f : pre + gain - Calib::vuRefDbu;
        const float volt = std::pow (10.0f, vuDb / 20.0f);
        const float ang = -45.0f + 90.0f * juce::jmin (volt / 1.4125f, 1.08f);

        g.saveState();
        g.reduceClipRegion (kVuFace.toNearestInt());
        const auto c = kVuPivot;
        const auto tip = polar (c, ang, 99.0f * s);

        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.drawLine (c.x + 2.0f, c.y + 2.5f, tip.x + 2.0f, tip.y + 2.5f, 2.2f);
        g.setColour (Colour (0xff121212));
        g.drawLine (c.x, c.y, tip.x, tip.y, 1.8f);

        // pivot cover
        juce::ColourGradient cover (Colour (0xff2c2d30), c.x - 20, c.y - 30, Colour (0xff09090a), c.x + 20, c.y, false);
        g.setGradientFill (cover);
        g.fillEllipse (c.x - 29, c.y - 29, 58, 58);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.drawEllipse (c.x - 28.5f, c.y - 28.5f, 57, 57, 1.0f);

        // glass
        juce::ColourGradient glass (Colour (0x4dffffff), kVuFace.getX() + 0.25f * kVuFace.getWidth(), kVuFace.getY(),
                                    Colour (0x00ffffff), kVuFace.getX() + 0.25f * kVuFace.getWidth() + 0.7f * kVuFace.getWidth(), kVuFace.getY(), true);
        g.setGradientFill (glass);
        g.fillRect (kVuFace);
        g.restoreState();
    }

    static void fillBand (juce::Graphics& g, Rectangle<float> r, Colour top, Colour bottom)
    {
        if (r.getHeight() <= 0.0f)
            return;
        juce::ColourGradient cg (top, 0, r.getY(), bottom, 0, r.getBottom(), false);
        g.setGradientFill (cg);
        g.fillRect (r);
        juce::ColourGradient side (Colour (0x30ffffff), r.getX(), 0, Colour (0x40000000), r.getRight(), 0, false);
        side.addColour (0.4, Colour (0x00ffffff));
        side.addColour (0.7, Colour (0x00000000));
        g.setGradientFill (side);
        g.fillRect (r);
    }

    void drawPpmBar (juce::Graphics& g, float level, float peak) const
    {
        const float yt = ppmY (level);
        const float split = ppmY (0.0f);        // PPM 4 (0 dBu): orange below, yellow above
        const float bottom = kBarY + kBarH;

        if (level > -33.0f)
        {
            if (yt < split)
            {
                fillBand (g, { kBarX, yt, kBarW, split - yt }, Colour (0xffffec1a), Colour (0xffffd800));
                fillBand (g, { kBarX, split, kBarW, bottom - split }, Colour (0xfff7891f), Colour (0xffee6b10));
            }
            else
            {
                fillBand (g, { kBarX, yt, kBarW, bottom - yt }, Colour (0xfff7891f), Colour (0xffee6b10));
            }
        }

        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.fillRect (kBarX, ppmY (16.0f), kBarW, 1.0f);   // +16 dBu / -2 dBFS

        if (peak > -33.0f)
        {
            const float py = juce::jlimit (kBarY, bottom - 3.0f, ppmY (peak));
            g.setColour (Colour (0x66ffe48a));
            g.fillRect (kBarX, py - 1.0f, kBarW, 5.0f);
            g.setColour (Colour (0xfffff6cc));
            g.fillRect (kBarX, py, kBarW, 3.0f);
        }
    }

    void drawFader (juce::Graphics& g, float gain) const
    {
        const float cy = gainToCy (gain);
        const Rectangle<float> cap (kSlotCx - kCapW * 0.5f, cy - kCapH * 0.5f, kCapW, kCapH);

        juce::DropShadow (juce::Colours::black.withAlpha (0.55f), 9, { 0, 5 }).drawForRectangle (g, cap.toNearestInt());

        // silver body
        g.setColour (Colour (0xff17181a));
        g.fillRoundedRectangle (cap.expanded (1.0f), 5.0f);
        const float bandH = (kCapH - 6.0f - 2 * 3.0f) / 3.0f;
        for (int i = 0; i < 3; ++i)
        {
            const Rectangle<float> band (cap.getX() + 1.5f, cap.getY() + 3.0f + (float) i * (bandH + 3.0f), kCapW - 3.0f, bandH);
            juce::ColourGradient cg (Colour (0xfff7f8fa), 0, band.getY(), Colour (0xff9a9da3), 0, band.getBottom(), false);
            cg.addColour (0.35, Colour (0xffdfe1e4));
            g.setGradientFill (cg);
            g.fillRoundedRectangle (band, 2.0f);
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.drawLine (band.getX() + 2, band.getY() + 0.8f, band.getRight() - 2, band.getY() + 0.8f, 1.0f);
        }
        juce::ColourGradient edge (Colour (0x66000000), cap.getX(), 0, Colour (0x66000000), cap.getRight(), 0, false);
        edge.addColour (0.16, Colour (0x00000000));
        edge.addColour (0.84, Colour (0x00000000));
        g.setGradientFill (edge);
        g.fillRoundedRectangle (cap, 4.0f);

        if (draggingFader)
        {
            g.setColour (kAmber);
            g.drawRoundedRectangle (cap.expanded (2.5f), 6.0f, 1.8f);
        }
    }

    // small round "Reset All" key with a circular arrow
    static void drawRoundButton (juce::Graphics& g, juce::Point<float> c, bool lit)
    {
        const float r = kRoundR;
        const Rectangle<float> area (c.x - r, c.y - r, 2 * r, 2 * r);
        juce::DropShadow (juce::Colours::black.withAlpha (0.65f), 5, { 0, 2 }).drawForRectangle (g, area.toNearestInt());

        juce::ColourGradient body (lit ? Colour (0xff66686d) : Colour (0xff505257), c.x - r, c.y - r,
                                   Colour (0xff17181a), c.x + r, c.y + r, false);
        g.setGradientFill (body);
        g.fillEllipse (area);
        g.setColour (juce::Colours::black);
        g.drawEllipse (area, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.drawEllipse (area.reduced (1.5f), 1.0f);

        const Colour ink = lit ? kAmber : Colour (0xffd5d7db);
        const float ar = 4.2f, end = 5.7f;
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, ar, ar, 0.0f, 0.9f, end, true);
        g.setColour (ink);
        g.strokePath (arc, juce::PathStrokeType (1.6f));

        const juce::Point<float> radial { std::sin (end), -std::cos (end) };   // clockwise: tangent = (cos, sin)
        const juce::Point<float> tangent { std::cos (end), std::sin (end) };
        const juce::Point<float> pe { c.x + radial.x * ar, c.y + radial.y * ar };
        juce::Path head;
        head.addTriangle (pe.x + tangent.x * 3.4f, pe.y + tangent.y * 3.4f,
                          pe.x + radial.x * 2.4f, pe.y + radial.y * 2.4f,
                          pe.x - radial.x * 2.4f, pe.y - radial.y * 2.4f);
        g.fillPath (head);

        txt (g, "ALL", Rectangle<float> (c.x - 14, c.y + r + 1.5f, 28, 11), font (10.5f, true, 0.06f), kGreyText);
    }

    static void drawAutoButton (juce::Graphics& g, Rectangle<float> r, const juce::String& label, bool lit)
    {
        juce::DropShadow (juce::Colours::black.withAlpha (0.6f), 6, { 0, 3 }).drawForRectangle (g, r.toNearestInt());
        juce::ColourGradient body (lit ? Colour (0xff5a5c61) : Colour (0xff45474c), 0, r.getY(),
                                   lit ? Colour (0xff2a2b2e) : Colour (0xff1c1d20), 0, r.getBottom(), false);
        g.setGradientFill (body);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (juce::Colours::black);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.drawRoundedRectangle (r.reduced (1.5f), 5.0f, 1.0f);

        // the face of the key
        const auto key = r.reduced (6.0f);
        juce::ColourGradient face (Colour (0xff4a4c51), 0, key.getY(), Colour (0xff232427), 0, key.getBottom(), false);
        g.setGradientFill (face);
        g.fillRoundedRectangle (key, 3.0f);
        g.setColour (juce::Colours::white.withAlpha (0.14f));
        g.drawLine (key.getX() + 3, key.getY() + 1.0f, key.getRight() - 3, key.getY() + 1.0f, 1.0f);

        // amber LED bars on the top and bottom edge
        const Colour led = lit ? Colour (0xfffff0a0) : kAmber;
        for (float y : { r.getY() + 3.0f, r.getBottom() - 6.0f })
        {
            const Rectangle<float> bar (r.getCentreX() - 14, y, 28, 3.0f);
            juce::DropShadow (led.withAlpha (lit ? 0.9f : 0.55f), lit ? 10 : 6, { 0, 0 }).drawForRectangle (g, bar.toNearestInt());
            g.setColour (led);
            g.fillRoundedRectangle (bar, 1.5f);
        }

        txt (g, label, key, font (19, true, 0.08f), lit ? kAmber : Colour (0xffd5d7db));
    }

    PpmVuProcessor& proc;
    int flashAuto = 0, flashAll = 0, flashResetPpm = 0, flashResetGain = 0, statusTicks = 0;
    juce::String status;
    bool draggingFader = false;
};

// ============================================================================ editor

PpmVuEditor::PpmVuEditor (PpmVuProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setResizable (false, false);

    background = std::make_unique<Background>();
    live = std::make_unique<Live> (proc);
    addAndMakeVisible (*background);
    addAndMakeVisible (*live);

    nameBox.setMultiLine (false);
    nameBox.setReturnKeyStartsNewLine (false);
    nameBox.setJustification (juce::Justification::centred);
    nameBox.setFont (font (22));
    nameBox.setIndents (6, 2);
    nameBox.setTextToShowWhenEmpty ("TRACK NAME", Colour (0xff6b6e74));
    nameBox.setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    nameBox.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    nameBox.setColour (juce::TextEditor::focusedOutlineColourId, kAmber);
    nameBox.setColour (juce::TextEditor::textColourId, Colour (0xfff2f1ec));
    nameBox.setColour (juce::TextEditor::highlightColourId, Colour (0xff9c5a0e));
    nameBox.setColour (juce::CaretComponent::caretColourId, kAmber);
    nameBox.setText (proc.getTrackName(), false);
    nameBox.onReturnKey = [this] { commitName(); nameBox.giveAwayKeyboardFocus(); };
    nameBox.onEscapeKey = [this] { nameBox.setText (proc.getTrackName(), false); nameBox.giveAwayKeyboardFocus(); };
    nameBox.onFocusLost = [this] { commitName(); };
    addAndMakeVisible (nameBox);

    setSize (kW, kH);     // after the children exist: this calls resized()
    startTimerHz (30);
}

PpmVuEditor::~PpmVuEditor()
{
    stopTimer();
}

std::unique_ptr<juce::ComponentTraverser> PpmVuEditor::createFocusTraverser()
{
    return std::make_unique<NoAutoFocusTraverser>();
}

void PpmVuEditor::resized()
{
    if (background == nullptr || live == nullptr)
        return;

    const auto b = getLocalBounds();
    background->setBounds (b);
    live->setBounds (b);
    nameBox.setBounds (kNameBox.toNearestInt().reduced (2, 2));
}

void PpmVuEditor::commitName()
{
    const auto text = nameBox.getText();
    if (text != proc.getTrackName())
        proc.setTrackName (text);
}

void PpmVuEditor::timerCallback()
{
    if (! nameBox.hasKeyboardFocus (true))
    {
        const auto n = proc.getTrackName();
        if (nameBox.getText() != n)
            nameBox.setText (n, false);
    }
    live->tick();
}
