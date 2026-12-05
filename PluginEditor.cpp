#include "PluginEditor.h"

using namespace juce;

//==============================================================================
// Helpers
//==============================================================================
static Font mkFont (float height, bool bold = true)
{
    return Font (FontOptions (height, bold ? Font::bold : Font::plain));
}

static void drawGlowText (Graphics& g, const String& text, Rectangle<int> r, float size,
                          Colour glow, Colour core, Justification just, bool bold = true)
{
    g.setFont (mkFont (size, bold));
    for (float rad : { 4.0f, 2.5f, 1.2f })
    {
        g.setColour (glow.withAlpha (0.14f));
        for (int k = 0; k < 8; ++k)
        {
            const float ang = (float) k * MathConstants<float>::twoPi / 8.0f;
            g.drawText (text, r.translated ((int) std::round (std::cos (ang) * rad),
                                            (int) std::round (std::sin (ang) * rad)), just);
        }
    }
    g.setColour (core);
    g.drawText (text, r, just);
}

static void glowRect (Graphics& g, Rectangle<float> r, float corner, Colour c, float strength)
{
    for (float w : { 12.0f, 8.0f, 5.0f, 2.5f })
    {
        g.setColour (c.withAlpha (0.07f * strength));
        g.drawRoundedRectangle (r, corner, w);
    }
    g.setColour (c.withAlpha (0.95f));
    g.drawRoundedRectangle (r, corner, 1.8f);
}

//==============================================================================
// Look and feel
//==============================================================================
void CatLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                       float startAngle, float endAngle, Slider&)
{
    auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (10.0f);
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);

    // knob body
    auto body = Rectangle<float> (c.x - r * 0.72f, c.y - r * 0.72f, r * 1.44f, r * 1.44f);
    g.setGradientFill (ColourGradient (Colour (0xff4f2680), body.getX() + body.getWidth() * 0.3f,
                                       body.getY() + body.getHeight() * 0.2f,
                                       Colour (0xff150626), body.getRight(), body.getBottom(), true));
    g.fillEllipse (body);
    g.setColour (Palette::pink.withAlpha (0.35f + 0.5f * pos));
    g.drawEllipse (body, 1.8f);

    // track
    const float rt = r * 0.86f;
    Path track;
    track.addCentredArc (c.x, c.y, rt, rt, 0.0f, startAngle, endAngle, true);
    g.setColour (Colour (0xff2a1146));
    g.strokePath (track, PathStrokeType (8.0f, PathStrokeType::curved, PathStrokeType::rounded));

    // value arc with glow
    if (pos > 0.002f)
    {
        Path val;
        val.addCentredArc (c.x, c.y, rt, rt, 0.0f, startAngle, angle, true);

        for (float wdt : { 16.0f, 12.0f })
        {
            g.setColour (Palette::pink.withAlpha (0.12f));
            g.strokePath (val, PathStrokeType (wdt, PathStrokeType::curved, PathStrokeType::rounded));
        }

        g.setGradientFill (ColourGradient (Palette::purple, c.x - rt, c.y,
                                           Palette::pink,   c.x + rt, c.y, false));
        g.strokePath (val, PathStrokeType (8.0f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    // pointer
    Path ptr;
    ptr.addRoundedRectangle (-2.5f, -rt * 0.64f, 5.0f, rt * 0.36f, 2.0f);
    g.setColour (Colours::white);
    g.fillPath (ptr, AffineTransform::rotation (angle).translated (c.x, c.y));
}

void CatLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& btn, bool, bool)
{
    auto b = btn.getLocalBounds().toFloat().reduced (4.0f);
    const bool on = btn.getToggleState();
    auto left = b.removeFromLeft (b.getWidth() * 0.5f);
    auto right = b;

    auto half = [&] (Rectangle<float> r, bool active, const String& txt, Colour col)
    {
        if (active)
        {
            g.setColour (col.withAlpha (0.28f));
            g.fillRoundedRectangle (r.expanded (3.0f), 7.0f);
            g.setGradientFill (ColourGradient (col.brighter (0.25f), r.getX(), r.getY(),
                                               col.darker (0.45f), r.getX(), r.getBottom(), false));
            g.fillRoundedRectangle (r, 5.0f);
        }
        else
        {
            g.setColour (Palette::deepPurple);
            g.fillRoundedRectangle (r, 5.0f);
        }

        g.setColour (col.withAlpha (0.85f));
        g.drawRoundedRectangle (r, 5.0f, 1.5f);

        g.setFont (mkFont (14.0f));
        g.setColour (active ? Colours::white : col.withAlpha (0.55f));
        g.drawText (txt, r.toNearestInt(), Justification::centred);
    };

    half (left,  on,  "ON",  Palette::pink);
    half (right, !on, "OFF", Palette::purple);
}

//==============================================================================
// Editor
//==============================================================================
BalloonCatAudioProcessorEditor::BalloonCatAudioProcessorEditor (BalloonCatAudioProcessor& p)
    : AudioProcessorEditor (&p),
      proc (p),
      driveAtt (p.apvts, "drive", drive),
      powerAtt (p.apvts, "power", power)
{
    setLookAndFeel (&laf);

    drive.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    drive.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    drive.setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
    drive.setDoubleClickReturnValue (true, 0.3);
    addAndMakeVisible (drive);

    power.setButtonText ({});
    addAndMakeVisible (power);

    angry = (float) drive.getValue();

    setSize (780, 420);
    startTimerHz (30);
}

BalloonCatAudioProcessorEditor::~BalloonCatAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void BalloonCatAudioProcessorEditor::resized()
{
    power.setBounds (390, 92, 112, 30);
    drive.setBounds (500, 120, 180, 180);
}

void BalloonCatAudioProcessorEditor::timerCallback()
{
    phase += 1.0f / 30.0f;

    const float p = proc.outLevel.exchange (0.0f);
    level = jmax (p, level * 0.86f);

    const float target = jlimit (0.0f, 1.0f, (float) drive.getValue());
    angry += (target - angry) * 0.2f;

    repaint();
}

//==============================================================================
void BalloonCatAudioProcessorEditor::paint (Graphics& g)
{
    const float W = (float) getWidth(), H = (float) getHeight();
    const bool awake = power.getToggleState();
    const float a = awake ? angry : 0.0f;

    // ---- background
    g.setGradientFill (ColourGradient (Colour (0xff10041c), 0, 0, Colour (0xff2e0b4d), W, H, false));
    g.fillAll();

    auto blob = [&] (Point<float> c, float rad, Colour col)
    {
        g.setGradientFill (ColourGradient (col, c.x, c.y, col.withAlpha (0.0f), c.x + rad, c.y, true));
        g.fillEllipse (c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f);
    };

    const float pulse = 0.5f + 0.5f * std::sin (phase * 2.0f);
    blob ({ 590.0f, 210.0f }, 260.0f, Palette::pink.withAlpha ((awake ? 0.16f + 0.30f * a : 0.06f) + 0.04f * pulse));
    blob ({ W * 0.04f, H * 0.98f }, 300.0f, Palette::purple.withAlpha (0.38f));
    blob ({ W * 0.60f, 0.0f }, 240.0f, Palette::purple.withAlpha (0.32f));
    blob ({ W, H }, 220.0f, Palette::pink.withAlpha (0.18f));

    // ---- outer frame
    glowRect (g, getLocalBounds().toFloat().reduced (7.0f), 14.0f,
              Palette::purple.interpolatedWith (Palette::pink, 0.35f + 0.4f * a), 1.0f);

    // ---- cat panel
    drawCat (g, { 24.0f, 24.0f, 340.0f, 340.0f }, a, awake);

    // ---- title box
    Rectangle<float> titleBox (390.0f, 24.0f, 296.0f, 56.0f);
    g.setColour (Colour (0xff12041f).withAlpha (0.75f));
    g.fillRoundedRectangle (titleBox, 8.0f);
    glowRect (g, titleBox, 8.0f, Palette::pink, 1.0f);
    drawGlowText (g, "BALLOON CAT", titleBox.toNearestInt(), 31.0f, Palette::pink, Colours::white,
                  Justification::centred);

    // little tag in the corner (the "#x" bit from the sketch)
    Rectangle<float> tag (696.0f, 30.0f, 60.0f, 26.0f);
    g.setColour (Colour (0xff12041f).withAlpha (0.75f));
    g.fillRoundedRectangle (tag, 5.0f);
    glowRect (g, tag, 5.0f, Palette::purple, 0.8f);
    g.setFont (mkFont (13.0f));
    g.setColour (Palette::purple.brighter (0.6f));
    g.drawText ("VST3", tag.toNearestInt(), Justification::centred);

    // ---- CAT MODE label beside ON/OFF
    drawGlowText (g, "CAT MODE", { 514, 92, 170, 30 }, 17.0f, Palette::pink,
                  Colour (0xffffd9f5), Justification::centredLeft);

    // ---- knob label
    const float v = (float) drive.getValue();
    const String word = v < 0.2f ? "PURR" : v < 0.5f ? "MEOW" : v < 0.8f ? "HISS" : "RAGE";
    drawGlowText (g, word + "   " + String (roundToInt (v * 100.0f)) + "%", { 490, 302, 200, 26 },
                  16.0f, Palette::pink, Colours::white.withAlpha (0.92f), Justification::centred);

    // ---- meter
    drawMeter (g, { 390.0f, 336.0f, 366.0f, 28.0f });

    // ---- signature
    g.setFont (mkFont (14.0f, false));
    g.setColour (Colour (0xffd9b8ff));
    g.drawText ("made by", Rectangle<int> (28, 374, 64, 34), Justification::centredLeft);
    drawGlowText (g, "USHEAR", { 90, 374, 220, 34 }, 27.0f, Palette::pink, Colours::white,
                  Justification::centredLeft);
}

//==============================================================================
void BalloonCatAudioProcessorEditor::drawMeter (Graphics& g, Rectangle<float> area)
{
    constexpr int numSegs = 6;
    const float thresholds[numSegs] { -30.0f, -20.0f, -12.0f, -6.0f, -2.0f, -0.2f };
    const float db = Decibels::gainToDecibels (level, -100.0f);

    const float gap = 6.0f;
    const float segW = (area.getWidth() - gap * (numSegs - 1)) / (float) numSegs;

    for (int i = 0; i < numSegs; ++i)
    {
        Rectangle<float> r (area.getX() + (float) i * (segW + gap), area.getY(), segW, area.getHeight());
        const bool lit = db > thresholds[i];
        const auto col = Palette::purple.interpolatedWith (Palette::hotPink, (float) i / (float) (numSegs - 1));

        if (lit)
        {
            g.setColour (col.withAlpha (0.22f));
            g.fillRoundedRectangle (r.expanded (4.0f), 7.0f);
            g.setGradientFill (ColourGradient (col.brighter (0.4f), r.getX(), r.getY(),
                                               col.darker (0.3f), r.getX(), r.getBottom(), false));
            g.fillRoundedRectangle (r, 4.0f);
        }
        else
        {
            g.setColour (Palette::deepPurple);
            g.fillRoundedRectangle (r, 4.0f);
        }

        g.setColour (col.withAlpha (lit ? 0.95f : 0.4f));
        g.drawRoundedRectangle (r, 4.0f, 1.5f);
    }
}

//==============================================================================
void BalloonCatAudioProcessorEditor::drawCat (Graphics& g, Rectangle<float> area, float a, bool awake)
{
    // panel frame glow (drawn before clipping)
    glowRect (g, area, 14.0f, Palette::pink.interpolatedWith (Colour (0xffff3b1f), a), 1.2f);

    g.saveState();
    Path clip;
    clip.addRoundedRectangle (area, 14.0f);
    g.reduceClipRegion (clip);

    const Colour angryRed (0xff7a0a1a);

    // ---- sky
    {
        ColourGradient sky (Colour (0xff3b1a7a).interpolatedWith (angryRed, a * 0.55f), area.getX(), area.getY(),
                            Colour (0xffff7ab8).interpolatedWith (Colour (0xffff5a2a), a * 0.6f),
                            area.getX(), area.getBottom(), false);
        sky.addColour (0.55, Colour (0xffb44bdc).interpolatedWith (Colour (0xffc01a3a), a * 0.6f));
        g.setGradientFill (sky);
        g.fillRect (area);
    }

    // ---- skyline
    {
        const float hs[] { 0.18f, 0.30f, 0.22f, 0.40f, 0.26f, 0.34f, 0.20f, 0.46f, 0.28f, 0.24f, 0.36f, 0.21f };
        const int nB = (int) std::size (hs);
        const float bw = area.getWidth() / (float) nB;

        for (int i = 0; i < nB; ++i)
        {
            const float bh = hs[i] * area.getHeight() * 0.62f;
            Rectangle<float> b (area.getX() + (float) i * bw, area.getBottom() - bh, bw + 1.0f, bh);
            g.setColour (Colour (0xff160a2b));
            g.fillRect (b);

            g.setColour (Palette::pink.withAlpha (0.55f));
            for (int wy = 0; wy < 7; ++wy)
                for (int wx = 0; wx < 3; ++wx)
                    if ((i * 7 + wx * 13 + wy * 5) % 5 == 0)
                        g.fillRect (b.getX() + 5.0f + (float) wx * (bw - 10.0f) / 3.0f,
                                    b.getY() + 8.0f + (float) wy * 14.0f, 4.0f, 5.0f);
        }
    }

    // ---- cat geometry
    const float bob = std::sin (phase * 1.6f) * 5.0f;
    const float shake = a * a * std::sin (phase * 55.0f) * 3.0f;
    const float puff = 1.0f + 0.12f * a + 0.03f * jmin (level, 1.0f);
    const Point<float> c (area.getCentreX() + shake, area.getY() + area.getHeight() * 0.44f + bob);
    const float r = area.getWidth() * 0.29f * puff;

    const Colour bodyCol = awake ? Colour (0xffffd51a).interpolatedWith (Colour (0xffff4a1c), a)
                                 : Colour (0xffe9c640);

    // aura
    {
        const auto aura = Palette::pink.interpolatedWith (Colour (0xffff3b1f), a).withAlpha (0.45f);
        g.setGradientFill (ColourGradient (aura, c.x, c.y, aura.withAlpha (0.0f), c.x + r * 1.9f, c.y, true));
        g.fillEllipse (c.x - r * 1.9f, c.y - r * 1.9f, r * 3.8f, r * 3.8f);
    }

    // balloon string
    {
        const float sway = std::sin (phase * 2.2f) * 10.0f;
        Path s;
        s.startNewSubPath (c.x, c.y + r * 0.98f);
        s.cubicTo (c.x + 16.0f + sway, c.y + r + 30.0f,
                   c.x - 18.0f - sway, c.y + r + 70.0f,
                   c.x + 4.0f, area.getBottom());
        g.setColour (Colours::white.withAlpha (0.7f));
        g.strokePath (s, PathStrokeType (1.6f));

        Path knot;
        knot.addTriangle (c.x - 7.0f, c.y + r * 0.98f + 6.0f, c.x + 7.0f, c.y + r * 0.98f + 6.0f,
                          c.x, c.y + r * 0.98f - 2.0f);
        g.setColour (bodyCol.darker (0.4f));
        g.fillPath (knot);
    }

    // ears (behind head)
    for (int sIdx = 0; sIdx < 2; ++sIdx)
    {
        const float s = sIdx == 0 ? -1.0f : 1.0f;
        const Point<float> p1 (c.x + s * r * 0.15f, c.y - r * 0.92f);
        const Point<float> p2 (c.x + s * r * 0.88f, c.y - r * 0.50f);
        const Point<float> tip (c.x + s * r * (0.74f + 0.30f * a), c.y - r * (1.38f - 0.34f * a));

        Path ear;
        ear.addTriangle (p1.x, p1.y, p2.x, p2.y, tip.x, tip.y);
        g.setColour (bodyCol.darker (0.1f));
        g.fillPath (ear);

        const auto cen = (p1 + p2 + tip) / 3.0f;
        Path inner = ear;
        inner.applyTransform (AffineTransform::scale (0.55f, 0.55f, cen.x, cen.y));
        g.setColour (Colour (0xffff8fb8));
        g.fillPath (inner);
    }

    // body
    {
        Rectangle<float> body (c.x - r * 1.04f, c.y - r, r * 2.08f, r * 2.0f);
        g.setGradientFill (ColourGradient (bodyCol.brighter (0.55f), c.x - r * 0.35f, c.y - r * 0.45f,
                                           bodyCol.darker (0.55f), c.x + r * 0.75f, c.y + r * 0.85f, true));
        g.fillEllipse (body);

        // specular highlight
        Path hl;
        hl.addEllipse (c.x - r * 0.62f, c.y - r * 0.66f, r * 0.30f, r * 0.16f);
        hl.applyTransform (AffineTransform::rotation (-0.6f, c.x - r * 0.47f, c.y - r * 0.58f));
        g.setColour (Colours::white.withAlpha (0.55f));
        g.fillPath (hl);
    }

    // cheeks
    g.setColour (Colour (0xffff7aa8).withAlpha ((1.0f - a) * 0.35f));
    g.fillEllipse (c.x - r * 0.72f, c.y + r * 0.12f, r * 0.26f, r * 0.14f);
    g.fillEllipse (c.x + r * 0.46f, c.y + r * 0.12f, r * 0.26f, r * 0.14f);

    // whiskers
    g.setColour (Colour (0xff3a1a2a).withAlpha (0.55f));
    for (int sIdx = 0; sIdx < 2; ++sIdx)
    {
        const float s = sIdx == 0 ? -1.0f : 1.0f;
        for (int j = 0; j < 3; ++j)
        {
            const float ang = ((float) j - 1.0f) * 0.24f - a * 0.40f;
            const Point<float> st (c.x + s * r * 0.50f, c.y + r * (0.22f + 0.07f * (float) j));
            const Point<float> en (st.x + s * std::cos (ang) * r * 0.55f, st.y + std::sin (ang) * r * 0.55f);
            g.drawLine (st.x, st.y, en.x, en.y, 1.5f);
        }
    }

    // eyes
    const float er = r * 0.19f;
    for (int sIdx = 0; sIdx < 2; ++sIdx)
    {
        const float s = sIdx == 0 ? -1.0f : 1.0f;
        const float ex = c.x + s * r * 0.38f;
        const float ey = c.y - r * 0.08f;

        if (! awake)
        {
            // sleepy closed eyes
            Path closed;
            closed.startNewSubPath (ex - er, ey);
            closed.quadraticTo (ex, ey + er * 1.0f, ex + er, ey);
            g.setColour (Colour (0xff2b0f1a));
            g.strokePath (closed, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));
            continue;
        }

        Rectangle<float> eye (ex - er, ey - er, er * 2.0f, er * 2.0f);

        g.setColour (Colours::white);
        g.fillEllipse (eye);

        const float ir = er * 0.74f;
        g.setColour (Colour (0xff39c46b).interpolatedWith (Colour (0xffff2020), a));
        g.fillEllipse (ex - ir, ey - ir, ir * 2.0f, ir * 2.0f);

        const float pw = er * 0.55f * (1.0f - 0.65f * a);
        g.setColour (Colour (0xff12040e));
        g.fillEllipse (ex - pw, ey - er * 0.62f, pw * 2.0f, er * 1.24f);

        g.setColour (Colours::white.withAlpha (0.9f));
        g.fillEllipse (ex - er * 0.32f, ey - er * 0.45f, er * 0.28f, er * 0.28f);

        // angry eyelid + brow
        const Point<float> outer (ex + s * er * 1.5f, ey - er * 1.55f);
        const Point<float> inner (ex - s * er * 1.5f, ey - er * (1.55f - 1.45f * a));

        g.saveState();
        Path eyeClip;
        eyeClip.addEllipse (eye.expanded (1.0f));
        g.reduceClipRegion (eyeClip);

        Path lid;
        lid.startNewSubPath (outer);
        lid.lineTo (inner);
        lid.lineTo (inner.x, ey - er * 3.5f);
        lid.lineTo (outer.x, ey - er * 3.5f);
        lid.closeSubPath();
        g.setColour (bodyCol);
        g.fillPath (lid);
        g.restoreState();

        g.setColour (Colour (0xff2b0f1a).withAlpha (jlimit (0.0f, 1.0f, a * 4.0f)));
        g.drawLine (outer.x, outer.y - er * 0.1f, inner.x, inner.y - er * 0.1f, er * 0.32f);
    }

    // nose
    {
        Path nose;
        nose.addTriangle (c.x - r * 0.075f, c.y + r * 0.13f, c.x + r * 0.075f, c.y + r * 0.13f,
                          c.x, c.y + r * 0.215f);
        g.setColour (Colour (0xffff6f9f));
        g.fillPath (nose);
    }

    // mouth: smile (omega) when calm -> frown when angry
    {
        const float my = c.y + r * 0.30f;
        const float m = r * 0.17f;
        const float k = jmap (a, r * 0.10f, -r * 0.14f);

        Path mouth;
        mouth.startNewSubPath (c.x, c.y + r * 0.215f);
        mouth.lineTo (c.x, my);
        mouth.startNewSubPath (c.x, my);
        mouth.quadraticTo (c.x - m * 0.5f, my + k * 2.0f, c.x - m * 1.15f, my + k * 0.2f);
        mouth.startNewSubPath (c.x, my);
        mouth.quadraticTo (c.x + m * 0.5f, my + k * 2.0f, c.x + m * 1.15f, my + k * 0.2f);

        g.setColour (Colour (0xff2b0f1a));
        g.strokePath (mouth, PathStrokeType (2.6f, PathStrokeType::curved, PathStrokeType::rounded));

        // little fangs when furious
        if (a > 0.6f)
        {
            const float fa = jlimit (0.0f, 1.0f, (a - 0.6f) * 3.0f);
            g.setColour (Colours::white.withAlpha (fa));
            for (float sx : { -1.0f, 1.0f })
            {
                Path fang;
                const float fx = c.x + sx * m * 0.85f;
                const float fy = my + k * 0.55f;
                fang.addTriangle (fx - r * 0.04f, fy, fx + r * 0.04f, fy, fx, fy + r * 0.11f);
                g.fillPath (fang);
            }
        }
    }

    // anger mark (#) when furious
    if (a > 0.55f)
    {
        const float fa = jlimit (0.0f, 1.0f, (a - 0.55f) * 3.0f);
        const Point<float> mc (c.x + r * 0.82f, c.y - r * 0.88f);
        const float sz = r * 0.20f;
        const float pop = 1.0f + 0.12f * std::sin (phase * 14.0f);

        Path hash;
        for (float o : { -0.38f, 0.38f })
        {
            hash.startNewSubPath (mc.x + o * sz, mc.y - sz);
            hash.lineTo (mc.x + o * sz, mc.y + sz);
            hash.startNewSubPath (mc.x - sz, mc.y + o * sz);
            hash.lineTo (mc.x + sz, mc.y + o * sz);
        }
        hash.applyTransform (AffineTransform::rotation (0.2f, mc.x, mc.y)
                                 .scaled (pop, pop, mc.x, mc.y));
        g.setColour (Colour (0xffff1f2f).withAlpha (fa));
        g.strokePath (hash, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    // zzz when off
    if (! awake)
    {
        const float f = std::fmod (phase * 0.6f, 1.0f);
        g.setColour (Colours::white.withAlpha (1.0f - f));
        g.setFont (mkFont (26.0f));
        g.drawText ("Z", Rectangle<float> (c.x + r * 0.9f, c.y - r * (0.9f + f * 0.5f), 30.0f, 30.0f).toNearestInt(),
                    Justification::centred);
        g.setFont (mkFont (18.0f));
        g.drawText ("z", Rectangle<float> (c.x + r * 0.75f, c.y - r * (0.7f + f * 0.4f), 24.0f, 24.0f).toNearestInt(),
                    Justification::centred);
    }

    g.restoreState();

    // re-stroke the frame crisply on top
    g.setColour (Palette::pink.interpolatedWith (Colour (0xffff3b1f), a).withAlpha (0.95f));
    g.drawRoundedRectangle (area, 14.0f, 2.0f);
}
