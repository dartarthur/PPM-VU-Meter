#include "PluginEditor.h"
#include <cmath>

namespace
{
    using juce::Colour;
    using juce::Rectangle;

    // ------------------------------------------------------------------ layout (px, window 720 x 550)
    constexpr int kW = 720, kH = 550;

    const Rectangle<float> kTrackBar   { 24, 0, 672, 48 };
    const Rectangle<float> kSyncButton { 542, 9, 140, 30 };
    const Rectangle<int>   kNameBox    { 98, 9, 432, 30 };

    const Rectangle<float> kVuPanel    { 42, 60, 270, 446 };
    const Rectangle<float> kPpmPanel   { 320, 60, 150, 446 };
    const Rectangle<float> kGainPanel  { 478, 60, 200, 446 };
    const Rectangle<float> kFooter     { 24, 520, 672, 30 };

    // VU
    const Rectangle<float> kVuHousing  { 52, 94, 250, 147 };
    const Rectangle<float> kVuFace     { 63, 105, 228, 125 };
    constexpr float kVuScale = 228.0f / 200.0f;
    const juce::Point<float> kVuPivot  { 63 + 100 * kVuScale, 105 + (150 - 25) * kVuScale };

    const Rectangle<float> kAutoBtn    { 52, 368, 118, 56 };
    const Rectangle<float> kAutoAllBtn { 184, 368, 118, 56 };
    const Rectangle<float> kTargetBox  { 52, 434, 250, 34 };
    const Rectangle<float> kStatus     { 52, 478, 250, 16 };

    // PPM
    constexpr float kBarX = 363, kBarY = 110, kBarW = 34, kBarH = 300;
    const Rectangle<float> kLevelBox   { 327, 436, 64, 44 };
    const Rectangle<float> kPeakBox    { 399, 436, 64, 44 };
    const Rectangle<float> kBarHit     { 357, 104, 46, 312 };

    // Gain
    const Rectangle<float> kFaderArea  { 478, 94, 200, 332 };
    constexpr float kCapH = 68, kCapW = 44;
    const Rectangle<float> kGainBox    { 518, 436, 120, 44 };

    // ------------------------------------------------------------------ colours
    const Colour kOrange   { 0xffff8a1f };
    const Colour kRedText  { 0xffff5a4d };
    const Colour kRedNum   { 0xffff3b2f };
    const Colour kYellow   { 0xffe6d84a };
    const Colour kGreyText { 0xff8d939c };

    // PPM: position (px from the top of the bar) for a level in dBu
    float ppmTop (float db)
    {
        static const float pts[][2] = { { 18.2f, 0 }, { 16, 13 }, { 12, 37 }, { 8, 61 }, { 4, 85 }, { 0, 109 },
                                        { -4, 133 }, { -8, 157 }, { -12, 181 }, { -16, 205 }, { -20, 229 },
                                        { -26, 256 }, { -36, 292 }, { -38.3f, 300 } };
        constexpr int n = (int) (sizeof (pts) / sizeof (pts[0]));
        if (db >= pts[0][0])     return 0.0f;
        if (db <= pts[n - 1][0]) return 300.0f;
        for (int i = 0; i < n - 1; ++i)
            if (db <= pts[i][0] && db >= pts[i + 1][0])
                return pts[i][1] + (pts[i][0] - db) / (pts[i][0] - pts[i + 1][0]) * (pts[i + 1][1] - pts[i][1]);
        return 300.0f;
    }

    juce::String fmtDb (float v)
    {
        if (v < -60.0f)
            return juce::String::fromUTF8 ("\xE2\x88\x92\xE2\x88\x9E");   // minus infinity
        return (v >= 0.0f ? "+" : juce::String::fromUTF8 ("\xE2\x88\x92")) + juce::String (std::abs (v), 1);
    }

    juce::Font sans (float h, bool bold = true)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultSansSerifFontName(), h,
                                              bold ? juce::Font::bold : juce::Font::plain));
    }

    juce::Font mono (float h)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, juce::Font::plain));
    }

    void txt (juce::Graphics& g, const juce::String& s, Rectangle<float> r, const juce::Font& f, Colour c,
              juce::Justification j = juce::Justification::centred)
    {
        g.setFont (f);
        g.setColour (c);
        g.drawText (s, r, j, false);
    }

    void screw (juce::Graphics& g, juce::Point<float> c, float r, float rot)
    {
        juce::ColourGradient cg (Colour (0xffa3a9b2), c.x - r * 0.3f, c.y - r * 0.4f, Colour (0xff2b2e34), c.x + r, c.y + r, true);
        g.setGradientFill (cg);
        g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.drawEllipse (c.x - r, c.y - r, r * 2, r * 2, 1.0f);
        const auto a = juce::degreesToRadians (rot);
        const juce::Point<float> d { std::cos (a) * r * 0.75f, std::sin (a) * r * 0.75f };
        g.setColour (Colour (0xff0d0e10));
        g.drawLine (c.x - d.x, c.y - d.y, c.x + d.x, c.y + d.y, 1.6f);
    }

    void panel (juce::Graphics& g, Rectangle<float> r)
    {
        juce::DropShadow (juce::Colours::black.withAlpha (0.55f), 10, { 0, 4 }).drawForRectangle (g, r.toNearestInt());
        juce::ColourGradient cg (Colour (0xff2d3138), 0, r.getY(), Colour (0xff121418), 0, r.getBottom(), false);
        cg.addColour (0.14, Colour (0xff1b1d22));
        g.setGradientFill (cg);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (juce::Colours::black);
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawLine (r.getX() + 4, r.getY() + 1.5f, r.getRight() - 4, r.getY() + 1.5f);
        g.setColour (Colour (0xff2a2e35));
        g.drawRoundedRectangle (r.reduced (1.5f), 4.0f, 1.0f);
    }

    void title (juce::Graphics& g, Rectangle<float> p, const juce::String& t, bool darkOnLight)
    {
        const float cy = p.getY() + 17.0f, cx = p.getCentreX();
        const Colour line = darkOnLight ? juce::Colours::black.withAlpha (0.45f) : Colour (0xff555b67);
        const Colour none = line.withAlpha (0.0f);
        {
            juce::ColourGradient cg (none, p.getX() + 14, cy, line, cx - 32, cy, false);
            g.setGradientFill (cg);
            g.fillRect (p.getX() + 14, cy, cx - 32 - (p.getX() + 14), 1.0f);
        }
        {
            juce::ColourGradient cg (line, cx + 32, cy, none, p.getRight() - 14, cy, false);
            g.setGradientFill (cg);
            g.fillRect (cx + 32, cy, p.getRight() - 14 - (cx + 32), 1.0f);
        }
        const auto box = Rectangle<float> (cx - 30, p.getY(), 60, 34);
        if (darkOnLight)
        {
            txt (g, t, box.translated (0, 1), sans (15), juce::Colours::white.withAlpha (0.5f));
            txt (g, t, box, sans (15), Colour (0xff26282b));
        }
        else
        {
            txt (g, t, box.translated (0, -1), sans (15), juce::Colours::black);
            txt (g, t, box, sans (15), Colour (0xffd9dce1));
        }
    }

    void display (juce::Graphics& g, Rectangle<float> r, bool onLightPanel = false)
    {
        juce::ColourGradient cg (Colour (0xff0b0b0c), 0, r.getY(), juce::Colours::black, 0, r.getBottom(), false);
        g.setGradientFill (cg);
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (Colour (0xff6b3a12));
        g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (onLightPanel ? 0.35f : 0.08f));
        g.drawLine (r.getX() + 3, r.getBottom() + 0.5f, r.getRight() - 3, r.getBottom() + 0.5f);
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
        // body
        {
            juce::ColourGradient cg (Colour (0xff1d2026), kW * 0.5f, 0, Colour (0xff0b0c0f), kW * 0.5f, 385.0f, true);
            g.setGradientFill (cg);
            g.fillRect (0, 0, kW, kH);
        }
        drawRails (g);
        drawTrackBar (g);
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
            const float x = side == 0 ? 0.0f : 696.0f;
            juce::ColourGradient cg (Colour (side == 0 ? 0xff1a1c21 : 0xff0e0f12), x, 0,
                                     Colour (side == 0 ? 0xff0e0f12 : 0xff1a1c21), x + 24, 0, false);
            g.setGradientFill (cg);
            g.fillRect (x, 0.0f, 24.0f, (float) kH);
            g.setColour (Colour (0xff343841));
            g.fillRect (side == 0 ? 23.0f : 696.0f, 0.0f, 1.0f, (float) kH);
            screw (g, { x + 12, 21 }, 7, side == 0 ? 35.0f : -30.0f);
            screw (g, { x + 12, 529 }, 7, side == 0 ? -20.0f : 15.0f);
        }
    }

    static void drawTrackBar (juce::Graphics& g)
    {
        juce::DropShadow (juce::Colours::black.withAlpha (0.5f), 6, { 0, 2 }).drawForRectangle (g, kTrackBar.toNearestInt());
        juce::ColourGradient cg (Colour (0xff30343b), 0, 0, Colour (0xff191b20), 0, 48, false);
        g.setGradientFill (cg);
        g.fillRect (kTrackBar);
        g.setColour (juce::Colours::white.withAlpha (0.1f));
        g.fillRect (kTrackBar.getX(), 0.0f, kTrackBar.getWidth(), 1.0f);
        g.setColour (juce::Colours::black);
        g.fillRect (kTrackBar.getX(), 47.0f, kTrackBar.getWidth(), 1.0f);
        txt (g, "TRACK", { 38, 0, 56, 48 }, sans (12), Colour (0xff9aa0a9), juce::Justification::centredLeft);
    }

    static void drawVuFaceScale (juce::Graphics& g)
    {
        const float s = kVuScale;
        const auto face = kVuFace;
        g.saveState();
        g.reduceClipRegion (face.toNearestInt());

        // paper
        {
            juce::ColourGradient cg (Colour (0xfff8edc4), face.getCentreX(), face.getY() + 0.85f * face.getHeight(),
                                     Colour (0xffcdb677), face.getCentreX() + face.getWidth() * 0.6f,
                                     face.getY() + 0.85f * face.getHeight(), true);
            g.setGradientFill (cg);
            g.fillRect (face);
            juce::ColourGradient vg (Colour (0x003a2a08), face.getCentreX(), face.getY() + 0.75f * face.getHeight(),
                                     Colour (0x993a2a08), face.getCentreX() + face.getWidth() * 0.62f,
                                     face.getY() + 0.75f * face.getHeight(), true);
            g.setGradientFill (vg);
            g.fillRect (face);
        }

        const Colour ink (0xff2a2418), red (0xffb3261e);
        const auto c = kVuPivot;

        // arcs
        {
            juce::Path red3;
            red3.addCentredArc (c.x, c.y, 99 * s, 99 * s, 0.0f,
                                juce::degreesToRadians (vuAngle (0.0f)), juce::degreesToRadians (45.0f), true);
            g.setColour (red);
            g.strokePath (red3, juce::PathStrokeType (4 * s));

            juce::Path arc;
            arc.addCentredArc (c.x, c.y, 105 * s, 105 * s, 0.0f,
                               juce::degreesToRadians (vuAngle (-20.0f)), juce::degreesToRadians (45.0f), true);
            g.setColour (ink);
            g.strokePath (arc, juce::PathStrokeType (1.2f * s));
        }

        // ticks and numbers
        struct Mark { float db; const char* label; bool red; };
        static const Mark marks[] = { { -20, "20", false }, { -10, "10", false }, { -7, "7", false }, { -5, "5", false },
                                      { -3, "3", false }, { -2, "2", false }, { -1, "1", false }, { 0, "0", false },
                                      { 1, "1", true }, { 2, "2", true }, { 3, "3", true } };
        for (auto& m : marks)
        {
            const float a = vuAngle (m.db);
            g.setColour (m.red ? red : ink);
            g.drawLine ({ polar (c, a, 93 * s), polar (c, a, 105 * s) }, 1.2f * s);
            const auto p = polar (c, a, 77 * s);
            txt (g, m.label, Rectangle<float> (p.x - 12, p.y - 7, 24, 14), sans (10), m.red ? red : ink);
        }

        txt (g, "VU", Rectangle<float> (c.x - 30, c.y - 52 * s - 9, 60, 20), sans (17), ink);

        // screw
        {
            const juce::Point<float> sc { face.getX() + 12 * s, face.getY() + (124 - 25) * s };
            juce::ColourGradient cg (Colour (0xffe2dcc9), sc.x - 2, sc.y - 2, Colour (0xff6c6451), sc.x + 5, sc.y + 5, true);
            g.setGradientFill (cg);
            g.fillEllipse (sc.x - 5, sc.y - 5, 10, 10);
            g.setColour (Colour (0xff3a3220));
            g.drawLine (sc.x - 3, sc.y + 2, sc.x + 3, sc.y - 2, 1.0f);
        }
        g.restoreState();
    }

    static void drawVuPanel (juce::Graphics& g)
    {
        panel (g, kVuPanel);
        title (g, kVuPanel, "VU", false);

        // housing
        {
            juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 8, { 0, 4 }).drawForRectangle (g, kVuHousing.toNearestInt());
            juce::ColourGradient chrome (Colour (0xffe4e7ec), kVuHousing.getX(), kVuHousing.getY(),
                                         Colour (0xff585c63), kVuHousing.getRight(), kVuHousing.getBottom(), false);
            chrome.addColour (0.45, Colour (0xff6d7178));
            chrome.addColour (0.70, Colour (0xffc9ccd1));
            g.setGradientFill (chrome);
            g.fillRoundedRectangle (kVuHousing, 9.0f);
            g.setColour (juce::Colours::black);
            g.drawRoundedRectangle (kVuHousing, 9.0f, 1.0f);

            const auto inner = kVuHousing.reduced (3.0f);
            juce::ColourGradient dark (Colour (0xff1b1d21), inner.getX(), inner.getY(), Colour (0xff050506), inner.getRight(), inner.getBottom(), false);
            g.setGradientFill (dark);
            g.fillRoundedRectangle (inner, 7.0f);
            g.setColour (juce::Colours::black);
            g.drawRoundedRectangle (inner, 7.0f, 1.0f);
            g.setColour (juce::Colours::black);
            g.fillRect (kVuFace.expanded (2.0f));
        }
        drawVuFaceScale (g);

        txt (g, juce::String::fromUTF8 ("0 VU = +4 dBu = \xE2\x88\x92" "14 dBFS"), { 52, 247, 250, 16 }, sans (12, false), kGreyText);

        // auto gain block
        txt (g, "AUTO GAIN", { 52, 342, 250, 16 }, sans (13), kGreyText, juce::Justification::centredLeft);
        display (g, kTargetBox);
        txt (g, "TARGET PEAK", kTargetBox.withTrimmedLeft (10), sans (11), kGreyText, juce::Justification::centredLeft);
        txt (g, "+16.0 dBu", kTargetBox.withTrimmedRight (10), mono (16), kOrange, juce::Justification::centredRight);
    }

    static void drawPpmPanel (juce::Graphics& g)
    {
        panel (g, kPpmPanel);
        title (g, kPpmPanel, "PPM", false);

        // frame of the bar
        {
            const auto frame = kBarHit;
            juce::DropShadow (Colour (0x33ff9a1e), 14, { 0, 0 }).drawForRectangle (g, frame.toNearestInt());
            g.setColour (Colour (0xff3d4148));
            g.fillRoundedRectangle (frame, 5.0f);
            g.setColour (Colour (0xff050506));
            g.fillRect (frame.reduced (3.0f));
            g.setColour (Colour (0xff140a04));
            g.fillRect (kBarX, kBarY, kBarW, kBarH);
        }

        // PPM marks 1..7
        const float oy = 110.0f;
        struct M { float top; const char* t; };
        static const M marks[] = { { 174, "1" }, { 150, "2" }, { 126, "3" }, { 102, "4" }, { 78, "5" }, { 54, "6" }, { 30, "7" } };
        for (auto& m : marks)
        {
            const bool four = juce::String (m.t) == "4";
            txt (g, m.t, { 339, oy + m.top - 1, 14, 14 }, sans (four ? 14.0f : 12.0f), four ? kOrange : kGreyText,
                 juce::Justification::centredRight);
        }

        // dBu numbers
        struct N { float top; const char* t; bool red; };
        static const N nums[] = { { 6, "16", true }, { 30, "12", true }, { 54, "8", true }, { 78, "4", false }, { 102, "0", false },
                                  { 126, "4", false }, { 150, "8", false }, { 174, "12", false }, { 198, "16", false },
                                  { 222, "20", false }, { 249, "26", false }, { 285, "36", false } };
        for (auto& n : nums)
            txt (g, n.t, { 411, oy + n.top, 40, 14 }, sans (14), n.red ? kRedNum : kYellow, juce::Justification::centredLeft);

        // readouts
        display (g, kLevelBox);
        display (g, kPeakBox);
        txt (g, "LEVEL", kLevelBox.withTrimmedLeft (6).withHeight (18), sans (10), kGreyText, juce::Justification::centredLeft);
        txt (g, "PEAK", kPeakBox.withTrimmedLeft (6).withHeight (18), sans (10), kGreyText, juce::Justification::centredLeft);
        txt (g, juce::String::fromUTF8 ("dBu \xC2\xB7 double-click: reset peak"), { 320, 482, 150, 16 }, sans (11, false), kGreyText);
    }

    static void drawGainPanel (juce::Graphics& g)
    {
        const auto r = kGainPanel;
        juce::DropShadow (juce::Colours::black.withAlpha (0.55f), 10, { 0, 4 }).drawForRectangle (g, r.toNearestInt());

        juce::ColourGradient metal (Colour (0xff868a8f), r.getX(), 0, Colour (0xff80838a), r.getRight(), 0, false);
        metal.addColour (0.30, Colour (0xffb6b9bd));
        metal.addColour (0.62, Colour (0xffa3a6aa));
        g.setGradientFill (metal);
        g.fillRoundedRectangle (r, 5.0f);

        // brushed lines
        g.saveState();
        g.reduceClipRegion (r.toNearestInt());
        for (float y = r.getY(); y < r.getBottom(); y += 2.0f)
        {
            g.setColour (juce::Colours::black.withAlpha (0.045f));
            g.fillRect (r.getX(), y, r.getWidth(), 1.0f);
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            g.fillRect (r.getX(), y + 1.0f, r.getWidth(), 1.0f);
        }
        juce::ColourGradient sheen (Colour (0x00ffffff), r.getX() + 0.28f * r.getWidth(), 0,
                                    Colour (0x00ffffff), r.getX() + 0.60f * r.getWidth(), 0, false);
        sheen.addColour (0.5, Colour (0x4dffffff));
        g.setGradientFill (sheen);
        g.fillRect (r);
        g.restoreState();

        g.setColour (juce::Colours::black);
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.drawLine (r.getX() + 4, r.getY() + 1.5f, r.getRight() - 4, r.getY() + 1.5f);

        for (auto p : { juce::Point<float> { r.getX() + 12, r.getY() + 12 }, { r.getRight() - 12, r.getY() + 12 },
                        { r.getX() + 12, r.getBottom() - 12 }, { r.getRight() - 12, r.getBottom() - 12 } })
        {
            juce::ColourGradient cg (Colour (0xffe6e8ea), p.x - 2, p.y - 2, Colour (0xff6f7378), p.x + 5, p.y + 5, true);
            g.setGradientFill (cg);
            g.fillEllipse (p.x - 4.5f, p.y - 4.5f, 9, 9);
            g.setColour (Colour (0xff33363a));
            g.drawLine (p.x - 3, p.y + 2, p.x + 3, p.y - 2, 1.0f);
        }

        title (g, r, "GAIN", true);

        // slot
        {
            const Rectangle<float> slot (543, 109, 10, 302);
            g.setColour (Colour (0x66ffffff));
            g.fillRoundedRectangle (slot.expanded (3.0f), 7.0f);
            g.setColour (Colour (0xff5f6368));
            g.fillRoundedRectangle (slot.expanded (2.0f), 6.5f);
            juce::ColourGradient cg (Colour (0xff030304), slot.getX(), 0, Colour (0xff030304), slot.getRight(), 0, false);
            cg.addColour (0.5, Colour (0xff26282c));
            g.setGradientFill (cg);
            g.fillRoundedRectangle (slot, 5.0f);
        }

        // ticks and numbers
        struct G { float b; const char* t; };
        static const G gv[] = { { 290, "+24" }, { 257, "+18" }, { 224, "+12" }, { 191, "+6" }, { 158, "0" },
                                { 125, "-6" }, { 92, "-12" }, { 59, "-18" }, { 26, "-24" } };
        for (auto& v : gv)
        {
            const bool zero = juce::String (v.t) == "0";
            const float y = 426.0f - v.b - 16.0f;               // text box top
            const float ty = 426.0f - (v.b + 8.0f);             // tick position
            g.setColour (Colour (0xff2a2c2f));
            g.fillRect (578.0f, ty - (zero ? 2.0f : 1.0f), zero ? 16.0f : 10.0f, zero ? 2.0f : 1.0f);
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.fillRect (578.0f, ty, zero ? 16.0f : 10.0f, 1.0f);

            auto label = juce::String (v.t).replace ("-", juce::String::fromUTF8 ("\xE2\x88\x92"));
            txt (g, label, { 600, y + 1, 60, 16 }, sans (zero ? 18.0f : 16.0f), juce::Colours::white.withAlpha (0.45f), juce::Justification::centredLeft);
            txt (g, label, { 600, y, 60, 16 }, sans (zero ? 18.0f : 16.0f), Colour (0xff1f2124), juce::Justification::centredLeft);
        }

        display (g, kGainBox, true);
        txt (g, "GAIN", kGainBox.withTrimmedLeft (8).withHeight (18), sans (10), kGreyText, juce::Justification::centredLeft);
        txt (g, "dB", kGainBox.withTrimmedRight (8).withHeight (18), sans (10), kGreyText, juce::Justification::centredRight);
        txt (g, "double-click: 0 dB", { 478, 482, 200, 16 }, sans (11, false), Colour (0xff2a2c2f));
    }

    static void drawFooter (juce::Graphics& g)
    {
        juce::ColourGradient cg (Colour (0xff15171b), 0, kFooter.getY(), Colour (0xff0c0d10), 0, kFooter.getBottom(), false);
        g.setGradientFill (cg);
        g.fillRect (kFooter);
        g.setColour (juce::Colours::black);
        g.fillRect (kFooter.getX(), kFooter.getY(), kFooter.getWidth(), 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillRect (kFooter.getX(), kFooter.getY() + 1, kFooter.getWidth(), 1.0f);

        txt (g, juce::String::fromUTF8 ("IEC 60268-10 TYPE IIa \xC2\xB7 0 dBu = \xE2\x88\x92" "18 dBFS \xC2\xB7 +16 dBu = \xE2\x88\x92" "2 dBFS"),
             kFooter.withTrimmedLeft (18), sans (11, false), kGreyText, juce::Justification::centredLeft);
        txt (g, "VST3", kFooter.withTrimmedRight (18), sans (11, false), kGreyText, juce::Justification::centredRight);
    }
};

// ============================================================================ live layer

class PpmVuEditor::Live : public juce::Component
{
public:
    explicit Live (PpmVuProcessor& p) : proc (p)
    {
        setOpaque (false);

        // overlay for the bar: segment gaps + side shading
        scan = juce::Image (juce::Image::ARGB, (int) kBarW, (int) kBarH, true);
        juce::Graphics gi (scan);
        juce::ColourGradient side (Colour (0x38ffffff), 0, 0, Colour (0x4d000000), kBarW, 0, false);
        side.addColour (0.35, Colour (0x00ffffff));
        side.addColour (0.65, Colour (0x00000000));
        gi.setGradientFill (side);
        gi.fillRect (0.0f, 0.0f, kBarW, kBarH);
        gi.setColour (juce::Colours::black.withAlpha (0.55f));
        for (int y = 2; y < (int) kBarH; y += 3)
            gi.fillRect (0, y, (int) kBarW, 1);
    }

    void tick()
    {
        if (flashAuto > 0) --flashAuto;
        if (flashAll > 0)  --flashAll;
        if (statusTicks > 0 && --statusTicks == 0) status = {};
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const float gain  = proc.getGainDb();
        const float pre   = proc.getPpmPreDbu();
        const float maxPre = proc.getMaxPreDbu();
        const float level = pre    < -100.0f ? -200.0f : pre + gain;
        const float peak  = maxPre < -100.0f ? -200.0f : maxPre + gain;

        drawSyncButton (g);
        drawVuNeedle (g, gain);
        drawPpmBar (g, level, peak);

        // readouts
        const auto val = [&g] (Rectangle<float> box, float v)
        {
            txt (g, fmtDb (v), box.withTrimmedTop (16).withTrimmedRight (6), mono (16), v > 16.05f ? kRedText : kOrange,
                 juce::Justification::centredRight);
        };
        val (kLevelBox, level);
        val (kPeakBox, peak);
        txt (g, fmtDb (gain), kGainBox.withTrimmedTop (16).withTrimmedRight (8), mono (16), kOrange, juce::Justification::centredRight);

        drawFader (g, gain);
        drawAutoButton (g, kAutoBtn, "AUTO", flashAuto > 0);
        drawAutoButton (g, kAutoAllBtn, "AUTO ALL", flashAll > 0);
        txt (g, status, kStatus, sans (13), kOrange, juce::Justification::centredLeft);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto p = e.position;
        if (kSyncButton.contains (p))
        {
            proc.useDawName();
            repaint();
        }
        else if (kAutoBtn.contains (p))
        {
            flashAuto = 18;
            if (proc.autoGain())
                setStatus ("Gain set to " + fmtDb (proc.getGainDb()) + " dB");
            else
                setStatus ("No signal yet - play audio first");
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
        else if (kPeakBox.contains (p) || kBarHit.contains (p) || kLevelBox.contains (p))
            proc.resetMax();
    }

    juce::MouseCursor getMouseCursor() override
    {
        const auto p = getMouseXYRelative().toFloat();
        if (kFaderArea.contains (p))
            return juce::MouseCursor::UpDownResizeCursor;
        if (kSyncButton.contains (p) || kAutoBtn.contains (p) || kAutoAllBtn.contains (p))
            return juce::MouseCursor::PointingHandCursor;
        return juce::MouseCursor::NormalCursor;
    }

private:
    void setStatus (const juce::String& s) { status = s; statusTicks = 90; }

    void gainFromY (float y)
    {
        const float capFrac = kCapH / kFaderArea.getHeight();
        const float f = (kFaderArea.getBottom() - y - kCapH * 0.5f) / (kFaderArea.getHeight() * (1.0f - capFrac));
        const float g = std::round ((-24.0f + juce::jlimit (0.0f, 1.0f, f) * 48.0f) * 10.0f) / 10.0f;
        if (std::abs (g - proc.getGainDb()) > 0.001f)
            proc.setGainDb (g);
    }

    void drawSyncButton (juce::Graphics& g) const
    {
        juce::ColourGradient cg (Colour (0xff383d45), 0, kSyncButton.getY(), Colour (0xff1b1d22), 0, kSyncButton.getBottom(), false);
        g.setGradientFill (cg);
        g.fillRoundedRectangle (kSyncButton, 3.0f);
        g.setColour (juce::Colours::black);
        g.drawRoundedRectangle (kSyncButton, 3.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.drawLine (kSyncButton.getX() + 3, kSyncButton.getY() + 1.5f, kSyncButton.getRight() - 3, kSyncButton.getY() + 1.5f);
        const bool manual = proc.isManualName();
        txt (g, manual ? "SYNC FROM DAW" : "NAME FROM DAW", kSyncButton, sans (12), manual ? kOrange : Colour (0xff9aa0a9));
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
        const auto tip = polar (c, ang, 104 * s);

        g.setColour (juce::Colours::black.withAlpha (0.28f));
        g.drawLine (c.x + 1.6f, c.y + 2.2f, tip.x + 1.6f, tip.y + 2.2f, 2.0f);
        g.setColour (Colour (0xff141414));
        g.drawLine (c.x, c.y, tip.x, tip.y, 1.7f);
        g.setColour (Colour (0xff17181b));
        g.fillEllipse (c.x - 34 * s, c.y - 34 * s, 68 * s, 68 * s);

        // glass
        juce::ColourGradient glass (Colour (0x52ffffff), kVuFace.getX() + 0.28f * kVuFace.getWidth(), kVuFace.getY(),
                                    Colour (0x00ffffff), kVuFace.getX() + 0.28f * kVuFace.getWidth() + 0.6f * kVuFace.getWidth(), kVuFace.getY(), true);
        g.setGradientFill (glass);
        g.fillRect (kVuFace);
        g.restoreState();
    }

    static void fillH (juce::Graphics& g, Rectangle<float> r, Colour a, Colour b, Colour c, Colour d)
    {
        if (r.getHeight() <= 0.0f)
            return;
        juce::ColourGradient cg (a, r.getX(), 0, d, r.getRight(), 0, false);
        cg.addColour (0.35, b);
        cg.addColour (0.65, c);
        g.setGradientFill (cg);
        g.fillRect (r);
    }

    void drawPpmBar (juce::Graphics& g, float level, float peak) const
    {
        const float yt = kBarY + ppmTop (level);
        const float split = kBarY + 85.0f;     // 4 dBu: orange below, yellow above
        const float bottom = kBarY + kBarH;

        if (level > -39.0f)
        {
            if (yt < split)
            {
                fillH (g, { kBarX, yt, kBarW, split - yt }, Colour (0xffb88a0c), Colour (0xffffd42e), Colour (0xffffe463), Colour (0xffa87d08));
                fillH (g, { kBarX, split, kBarW, bottom - split }, Colour (0xffb84306), Colour (0xffff8a1a), Colour (0xffff7a10), Colour (0xffa83c05));
            }
            else
            {
                fillH (g, { kBarX, yt, kBarW, bottom - yt }, Colour (0xffb84306), Colour (0xffff8a1a), Colour (0xffff7a10), Colour (0xffa83c05));
            }
        }

        g.drawImageAt (scan, (int) kBarX, (int) kBarY);

        g.setColour (juce::Colours::white.withAlpha (0.75f));
        g.fillRect (kBarX, kBarY + 13.0f, kBarW, 1.0f);   // +16 dBu / -2 dBFS

        if (peak > -38.0f)
        {
            const float py = juce::jlimit (kBarY, bottom - 3.0f, kBarY + ppmTop (peak));
            g.setColour (Colour (0x66ffd42e));
            g.fillRect (kBarX, py - 1.0f, kBarW, 5.0f);
            g.setColour (Colour (0xfffff3b0));
            g.fillRect (kBarX, py, kBarW, 3.0f);
        }
    }

    void drawFader (juce::Graphics& g, float gain) const
    {
        const float f = (gain + 24.0f) / 48.0f;
        const float capBottom = kFaderArea.getBottom() - f * (kFaderArea.getHeight() - kCapH);
        const Rectangle<float> cap (526.0f, capBottom - kCapH, kCapW, kCapH);

        juce::DropShadow (juce::Colours::black.withAlpha (0.5f), 8, { 0, 5 }).drawForRectangle (g, cap.toNearestInt());

        juce::ColourGradient cg (Colour (0xffa9a9a5), 0, cap.getY(), Colour (0xffb9b8b3), 0, cap.getBottom(), false);
        cg.addColour (0.14, Colour (0xfff4f3ef));
        cg.addColour (0.30, Colour (0xffd6d5d0));
        cg.addColour (0.44, Colour (0xffb5b4af));
        cg.addColour (0.46, Colour (0xff1b1b1b));
        cg.addColour (0.54, Colour (0xff1b1b1b));
        cg.addColour (0.56, Colour (0xff9d9c97));
        cg.addColour (0.72, Colour (0xfff6f5f1));
        cg.addColour (0.86, Colour (0xfffbfbf8));
        g.setGradientFill (cg);
        g.fillRoundedRectangle (cap, 3.0f);

        juce::ColourGradient edge (Colour (0x2e000000), cap.getX(), 0, Colour (0x2e000000), cap.getRight(), 0, false);
        edge.addColour (0.18, Colour (0x00000000));
        edge.addColour (0.82, Colour (0x00000000));
        g.setGradientFill (edge);
        g.fillRoundedRectangle (cap, 3.0f);

        g.setColour (Colour (0xff2a2a2a));
        g.drawRoundedRectangle (cap, 3.0f, 1.0f);
        if (draggingFader)
        {
            g.setColour (kYellow);
            g.drawRoundedRectangle (cap.expanded (2.0f), 4.0f, 2.0f);
        }
    }

    static void drawAutoButton (juce::Graphics& g, Rectangle<float> r, const juce::String& label, bool lit)
    {
        juce::ColourGradient hg (Colour (0xff41454c), 0, r.getY(), Colour (0xff17181b), 0, r.getBottom(), false);
        g.setGradientFill (hg);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (juce::Colours::black);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.2f));
        g.drawLine (r.getX() + 5, r.getY() + 1.5f, r.getRight() - 5, r.getY() + 1.5f);

        const auto key = r.reduced (5.0f);
        if (lit)
        {
            juce::DropShadow (Colour (0xa6ff5a32), 14, { 0, 0 }).drawForRectangle (g, key.toNearestInt());
            juce::ColourGradient cg (Colour (0xffffb199), key.getCentreX(), key.getY() + key.getHeight() * 0.4f,
                                     Colour (0xffe8553a), key.getCentreX() + key.getWidth() * 0.6f, key.getY() + key.getHeight() * 0.4f, true);
            g.setGradientFill (cg);
        }
        else
        {
            juce::ColourGradient cg (Colour (0xffe9e4dd), 0, key.getY(), Colour (0xffb9b4ad), 0, key.getBottom(), false);
            g.setGradientFill (cg);
        }
        g.fillRoundedRectangle (key, 3.0f);

        juce::ColourGradient gloss (Colour (0x59ffffff), 0, key.getY(), Colour (0x00ffffff), 0, key.getY() + key.getHeight() * 0.55f, false);
        g.setGradientFill (gloss);
        g.fillRoundedRectangle (key, 3.0f);

        txt (g, label, key, sans (19), Colour (0xff2b1a14));
    }

    PpmVuProcessor& proc;
    juce::Image scan;
    int flashAuto = 0, flashAll = 0, statusTicks = 0;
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
    nameBox.setFont (sans (18));
    nameBox.setColour (juce::TextEditor::backgroundColourId, Colour (0xff07080a));
    nameBox.setColour (juce::TextEditor::outlineColourId, Colour (0xff3a3f47));
    nameBox.setColour (juce::TextEditor::focusedOutlineColourId, kOrange);
    nameBox.setColour (juce::TextEditor::textColourId, Colour (0xfff4f3ee));
    nameBox.setColour (juce::TextEditor::highlightColourId, Colour (0xff9c4d0e));
    nameBox.setColour (juce::CaretComponent::caretColourId, kOrange);
    nameBox.setText (proc.getDisplayName(), false);
    nameBox.onReturnKey = [this] { commitName(); nameBox.giveAwayKeyboardFocus(); };
    nameBox.onEscapeKey = [this] { nameBox.setText (proc.getDisplayName(), false); nameBox.giveAwayKeyboardFocus(); };
    nameBox.onFocusLost = [this] { commitName(); };
    addAndMakeVisible (nameBox);

    setSize (kW, kH);     // after the children exist: this calls resized()
    startTimerHz (30);
}

PpmVuEditor::~PpmVuEditor()
{
    stopTimer();
}

void PpmVuEditor::resized()
{
    if (background == nullptr || live == nullptr)
        return;

    const auto b = getLocalBounds();
    background->setBounds (b);
    live->setBounds (b);
    nameBox.setBounds (kNameBox);
}

void PpmVuEditor::commitName()
{
    const auto text = nameBox.getText();
    if (text != proc.getDisplayName())
        proc.setManualName (text);
}

void PpmVuEditor::timerCallback()
{
    if (! nameBox.hasKeyboardFocus (true))
    {
        const auto n = proc.getDisplayName();
        if (nameBox.getText() != n)
            nameBox.setText (n, false);
    }
    live->tick();
}
