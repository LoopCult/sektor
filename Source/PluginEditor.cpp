#include "PluginEditor.h"
#include <BinaryData.h>

namespace
{
const auto cBg       = juce::Colour (0xff111111);
const auto cHeader   = juce::Colour (0xff1a1a1a);
const auto cPanel    = juce::Colour (0xff1a1a1a);
const auto cEdge     = juce::Colour (0xff2c2c2c);
const auto cAccent   = juce::Colour (0xffffe066);
const auto cText     = juce::Colour (0xfff3f3ef);
const auto cDim      = juce::Colour (0xff8d8d87);
const auto cLineBtn  = juce::Colour (0xff4a4a4a);
const auto cRed      = juce::Colour (0xffe0475a);

const juce::Colour bandColour[5] = { juce::Colour (0xffe0475a), juce::Colour (0xffe8903a), juce::Colour (0xffe3c447), juce::Colour (0xff5ee0c1), juce::Colour (0xff5b84e8) };

constexpr int W = 860, H = 520;
constexpr int colW = 135, colGap = 6, colTop = 46, colH = 466, colX0 = 10;      // six equal columns: five bands and the master
constexpr int masterX = colX0 + 5 * (colW + colGap);

float interpolate (const float* xs, const float* ys, int n, float x)
{
    if (x <= xs[0]) return ys[0];
    for (int i = 1; i < n; ++i)
        if (x <= xs[i])
            return ys[i - 1] + (ys[i] - ys[i - 1]) * (x - xs[i - 1]) / (xs[i] - xs[i - 1]);
    return ys[n - 1];
}

float toDb (float amp) { return 20.0f * std::log10 (juce::jmax (amp, 1.0e-6f)); }

// meter axis: 0 at the top (0 dBFS), 1 at the bottom
float meterFrac (float dB)
{
    static const float db[]   = { -80.0f, -48.0f, -36.0f, -24.0f, -12.0f, -6.0f, 0.0f };
    static const float frac[] = { 1.0f, 0.93f, 0.8f, 0.62f, 0.38f, 0.19f, 0.0f };
    return interpolate (db, frac, 7, dB);
}

juce::Typeface::Ptr typeface (bool bold)
{
    static const auto regular = juce::Typeface::createSystemTypefaceFor (BinaryData::InstrumentSansRegular_ttf, (size_t) BinaryData::InstrumentSansRegular_ttfSize);
    static const auto heavy   = juce::Typeface::createSystemTypefaceFor (BinaryData::InstrumentSansBold_ttf, (size_t) BinaryData::InstrumentSansBold_ttfSize);
    return bold ? heavy : regular;
}

juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (typeface (bold)).withHeight (size));
}

juce::String fmtHz (double f)
{
    return f >= 10000.0 ? juce::String (f / 1000.0, 1) + "k" : juce::String (juce::roundToInt (f));
}
}

// ---------------------------------------------------------------------------

class SektorLook : public juce::LookAndFeel_V4
{
public:
    SektorLook() { setDefaultSansSerifTypeface (typeface (false)); }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        const auto colour = s.findColour (juce::Slider::rotarySliderFillColourId);
        const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
        const bool showText = (bool) s.getProperties().getWithDefault ("text", false);
        const auto b = juce::Rectangle<int> (x, y, w, h).toFloat();
        const auto c = b.getCentre();
        const float R = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f - 2.0f;
        const float stroke = juce::jmax (3.0f, R * 0.09f);
        const float arcR = R - stroke * 0.5f;
        const float angle = startAngle + pos * (endAngle - startAngle);

        const float faceR = arcR - stroke * 1.5f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2a2c), c.x, c.y - faceR, juce::Colour (0xff19191a), c.x, c.y + faceR, false));
        g.fillEllipse (c.x - faceR, c.y - faceR, faceR * 2.0f, faceR * 2.0f);
        g.setColour (juce::Colour (0xff3a3a3c));
        g.drawEllipse (c.x - faceR, c.y - faceR, faceR * 2.0f, faceR * 2.0f, 1.0f);

        juce::Path track, value;
        track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (juce::Colour (0xff2e2e30));
        g.strokePath (track, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float mid = 0.5f * (startAngle + endAngle);
        const float a0 = bipolar ? juce::jmin (mid, angle) : startAngle, a1 = bipolar ? juce::jmax (mid, angle) : angle;
        if (a1 - a0 > 0.01f)
        {
            value.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, a0, a1, true);
            g.setColour (colour);
            g.strokePath (value, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        if (showText)
        {
            juce::String t = s.getTextFromValue (s.getValue()), sign;
            if (t.startsWithChar ('+') || t.startsWithChar ('-')) { sign = t.substring (0, 1); t = t.substring (1); }
            const auto f = font (R > 30.0f ? 17.0f : 13.0f);
            auto widthOf = [&f] (const juce::String& str)
            {
                juce::GlyphArrangement ga;
                ga.addLineOfText (f, str, 0.0f, 0.0f);
                return ga.getBoundingBox (0, -1, true).getWidth();
            };
            const float w = widthOf (t), ws = sign.isEmpty() ? 0.0f : widthOf (sign);
            g.setColour (cText);
            g.setFont (f);
            g.drawText (t, juce::Rectangle<float> (c.x - w * 0.5f - 2.0f, c.y - 12.0f, w + 4.0f, 24.0f), juce::Justification::centred);   // digits on the centre line
            if (sign.isNotEmpty())
                g.drawText (sign, juce::Rectangle<float> (c.x - w * 0.5f - ws - 3.0f, c.y - 12.0f, ws + 3.0f, 24.0f), juce::Justification::centredRight);
        }
        else if (R >= 20.0f)
        {
            const float dr = arcR - stroke * 1.9f, dotR = juce::jmax (2.5f, R * 0.04f);
            g.setColour (juce::Colours::white);
            g.fillEllipse (c.x + std::sin (angle) * dr - dotR, c.y - std::cos (angle) * dr - dotR, dotR * 2.0f, dotR * 2.0f);
        }
    }

    void drawCornerResizer (juce::Graphics& g, int w, int h, bool over, bool dragging) override
    {
        g.setColour (cDim.withAlpha (over || dragging ? 1.0f : 0.7f));
        for (int i = 1; i <= 3; ++i)
        {
            const float o = (float) i * 3.0f;
            g.drawLine ((float) w - 1.0f, (float) h - o, (float) w - o, (float) h - 1.0f, 1.0f);
        }
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
    {
        const auto r = b.getLocalBounds().toFloat();
        const bool on = b.getToggleState();
        const auto box = r.reduced (0.5f);
        if (on) { g.setColour (cAccent); g.fillRoundedRectangle (box, 4.0f); }
        else    { g.setColour (over ? cDim : cLineBtn); g.drawRoundedRectangle (box, 4.0f, 1.0f); }
        g.setColour (on ? juce::Colours::black : cText);
        g.setFont (font (13.0f, true));
        g.drawText (b.getButtonText(), r.toNearestInt(), juce::Justification::centred);
    }
};

// ---------------------------------------------------------------------------

// Peak meter of one band: left and right bars in the band colour, with a hold line and the channel letters under them.
class BandMeter : public juce::Component, private juce::Timer
{
public:
    BandMeter (SektorProcessor& p, int bandIndex) : proc (p), band (bandIndex) { startTimerHz (30); }

    void tick()
    {
        constexpr float dt = 1.0f / 30.0f;
        for (int c = 0; c < 2; ++c)
        {
            const float v = toDb (proc.takeBandPeak (band, c));
            level[c] = v > level[c] ? v : juce::jmax (v, level[c] - 30.0f * dt);
            if (v >= hold[c]) { hold[c] = v; holdTime[c] = 1.2f; }
            else if ((holdTime[c] -= dt) <= 0.0f) hold[c] = juce::jmax (level[c], hold[c] - 20.0f * dt);
        }
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const float w = (float) getWidth(), top = 2.0f, h = (float) getHeight() - 22.0f;
        const float xs[2] = { w * 0.5f - 22.0f, w * 0.5f + 8.0f };
        g.setFont (font (10.0f));
        for (int c = 0; c < 2; ++c)
        {
            const juce::Rectangle<float> r (xs[c], top, 14.0f, h);
            g.setColour (juce::Colour (0xff0e0e0f));
            g.fillRect (r);
            g.setColour (level[c] > 0.0f ? cRed : bandColour[band]);
            g.fillRect (r.withTop (top + h * meterFrac (level[c])));
            g.setColour (juce::Colour (0xffe8e8ea));
            g.fillRect (r.getX(), top + h * meterFrac (hold[c]) - 1.0f, r.getWidth(), 2.0f);
            g.setColour (cDim);
            g.drawText (c == 0 ? "L" : "R", (int) r.getX() - 6, (int) (top + h) + 4, 26, 14, juce::Justification::centred);
        }
    }

    void refresh() { tick(); }

private:
    void timerCallback() override { tick(); }

    SektorProcessor& proc;
    int band;
    float level[2] { -100.0f, -100.0f }, hold[2] { -100.0f, -100.0f }, holdTime[2] {};
};

// Stereo correlation: a bar growing from the centre to the right (in phase, green) or to the left (out of phase, red).
class CorrView : public juce::Component, private juce::Timer
{
public:
    explicit CorrView (SektorProcessor& p) : proc (p) { startTimerHz (30); }

    void tick()
    {
        const float v = proc.correlation();
        value += (v - value) * 0.25f;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        const auto bar = juce::Rectangle<float> (b.getX(), b.getY(), b.getWidth(), 10.0f);
        g.setColour (juce::Colour (0xff0e0e0f));
        g.fillRect (bar);
        const float cx = bar.getCentreX(), x = cx + value * bar.getWidth() * 0.5f;
        g.setColour (value >= 0.0f ? juce::Colour (0xff5fd17a) : cRed);
        g.fillRect (juce::Rectangle<float> (juce::jmin (cx, x), bar.getY(), std::abs (x - cx), bar.getHeight()));
        g.setColour (cDim);
        g.fillRect (cx - 0.5f, bar.getY() - 3.0f, 1.0f, bar.getHeight() + 6.0f);
        g.setFont (font (10.0f));
        g.drawText ("-1", (int) b.getX(), 14, 24, 12, juce::Justification::centredLeft);
        g.drawText ("+1", (int) b.getRight() - 24, 14, 24, 12, juce::Justification::centredRight);
    }

private:
    void timerCallback() override { tick(); }
    SektorProcessor& proc;
    float value = 0.0f;
};

// Four toggles L / R / Mid / Side for listening to one channel, the mid or the side; a click on the lit one switches back to stereo.
class MonitorGrid : public juce::Component
{
public:
    explicit MonitorGrid (juce::RangedAudioParameter& p)
        : att (p, [this] (float v) { index = juce::roundToInt (v); repaint(); })
    {
        att.sendInitialUpdate();
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int col = e.x < getWidth() / 2 ? 0 : 1, row = e.y < getHeight() / 2 ? 0 : 1;
        const int k = row * 2 + col + 1;
        att.setValueAsCompleteGesture (index == k ? 0.0f : (float) k);
    }

    void paint (juce::Graphics& g) override
    {
        static const char* labels[4] = { "L", "R", "Mid", "Side" };
        const float gap = 6.0f, w = ((float) getWidth() - gap) / 2.0f, h = ((float) getHeight() - gap) / 2.0f;
        for (int k = 0; k < 4; ++k)
        {
            const juce::Rectangle<float> r ((w + gap) * (float) (k % 2), (h + gap) * (float) (k / 2), w, h);
            const bool on = index == k + 1;
            if (on) { g.setColour (cAccent); g.fillRoundedRectangle (r, 4.0f); }
            else    { g.setColour (cLineBtn); g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f); }
            g.setColour (on ? juce::Colours::black : cText);
            g.setFont (font (13.0f, true));
            g.drawText (labels[k], r.toNearestInt(), juce::Justification::centred);
        }
    }

private:
    int index = 0;
    juce::ParameterAttachment att;
};

// The yellow tag on the border between two columns: drag up or down to move that crossover, double-click to type it.
class XoChip : public juce::Component
{
public:
    // eff: the value as it really works; lo / hi: how far the neighbouring crossovers let this one move (0 = no limit)
    XoChip (juce::RangedAudioParameter& p, std::function<float()> eff, std::function<float()> lo, std::function<float()> hi)
        : param (p), effective (std::move (eff)), lowLimit (std::move (lo)), highLimit (std::move (hi)),
          att (p, [this] (float) { repaint(); })
    {
        att.sendInitialUpdate();
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);

        edit.setJustification (juce::Justification::centred);
        edit.setFont (font (12.0f, true));
        edit.setColour (juce::TextEditor::backgroundColourId, cBg);
        edit.setColour (juce::TextEditor::textColourId, cAccent);
        edit.setColour (juce::TextEditor::outlineColourId, cAccent);
        edit.setColour (juce::TextEditor::focusedOutlineColourId, cAccent);
        edit.setColour (juce::CaretComponent::caretColourId, cAccent);
        edit.setColour (juce::TextEditor::highlightColourId, cAccent.withAlpha (0.3f));
        edit.setIndents (2, 4);
        edit.setInputRestrictions (8, "0123456789.,kKhHzZ ");
        edit.onReturnKey = [this] { commit(); };
        edit.onEscapeKey = [this] { stopEditing(); };
        edit.onFocusLost = [this] { if (editing) commit(); };
        edit.setVisible (false);
        addChildComponent (edit);
    }

    void resized() override { edit.setBounds (getLocalBounds()); }

    void mouseDown (const juce::MouseEvent&) override { if (editing) return; startValue = effective(); dragging = true; att.beginGesture(); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        // up raises the frequency, down lowers it (about an octave per 80 px)
        att.setValueAsPartOfGesture (limit (startValue * std::pow (2.0f, -(float) e.getDistanceFromDragStartY() / 80.0f)));
    }
    void mouseUp (const juce::MouseEvent&) override { if (dragging) att.endGesture(); dragging = false; }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        editing = true;
        edit.setText (fmtHz (effective()), false);
        edit.setVisible (true);
        edit.grabKeyboardFocus();
        edit.selectAll();
        repaint();
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& d) override
    {
        if (d.deltaY != 0.0f) att.setValueAsCompleteGesture (limit (effective() * (d.deltaY > 0.0f ? 1.06f : 1.0f / 1.06f)));
    }

    void paint (juce::Graphics& g) override
    {
        if (editing) return;
        const auto r = getLocalBounds().toFloat();
        g.setColour (cBg);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (cAccent);
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
        g.setFont (font (12.0f, true));
        g.drawText (fmtHz (effective()), r.toNearestInt(), juce::Justification::centred);
    }

private:
    float limit (float v) const
    {
        const auto range = param.getNormalisableRange();
        float lo = range.start, hi = range.end;
        if (const float l = lowLimit()  ; l > 0.0f) lo = juce::jmax (lo, l);
        if (const float h = highLimit() ; h > 0.0f) hi = juce::jmin (hi, h);
        if (lo > hi) lo = hi = juce::jlimit (range.start, range.end, lo);
        return juce::jlimit (lo, hi, v);
    }

    // accepts "3500", "3.5k", "3500 Hz"
    void commit()
    {
        auto t = edit.getText().trim().toLowerCase().replace ("hz", "").replace (",", ".").trim();
        double v = t.getDoubleValue();
        if (t.endsWithChar ('k')) v = t.dropLastCharacters (1).getDoubleValue() * 1000.0;
        if (v > 0.0) att.setValueAsCompleteGesture (limit ((float) v));
        stopEditing();
    }
    void stopEditing()
    {
        editing = false;
        edit.setVisible (false);
        repaint();
    }

    juce::RangedAudioParameter& param;
    std::function<float()> effective, lowLimit, highLimit;
    float startValue = 0.0f;
    bool editing = false, dragging = false;
    juce::TextEditor edit;
    juce::ParameterAttachment att;
};

class SegmentedChoice : public juce::Component
{
public:
    SegmentedChoice (juce::RangedAudioParameter& p, juce::StringArray labelsIn)
        : labels (std::move (labelsIn)), att (p, [this] (float v) { index = juce::roundToInt (v); repaint(); })
    {
        att.sendInitialUpdate();
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = juce::jlimit (0, labels.size() - 1, (int) ((float) e.x / (float) juce::jmax (1, getWidth()) * (float) labels.size()));
        att.setValueAsCompleteGesture ((float) i);
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        const float gap = 6.0f;
        const float w = (r.getWidth() - gap * (float) (labels.size() - 1)) / (float) labels.size();
        for (int i = 0; i < labels.size(); ++i)
        {
            const auto seg = juce::Rectangle<float> (r.getX() + (w + gap) * (float) i, r.getY(), w, r.getHeight());
            if (i == index) { g.setColour (cAccent); g.fillRoundedRectangle (seg, 4.0f); }
            else            { g.setColour (cLineBtn); g.drawRoundedRectangle (seg, 4.0f, 1.0f); }
            g.setColour (i == index ? juce::Colours::black : cText);
            g.setFont (font (13.0f, true));
            g.drawText (labels[i], seg.toNearestInt(), juce::Justification::centred);
        }
    }

private:
    juce::StringArray labels;
    int index = 0;
    juce::ParameterAttachment att;
};

class LogoLink : public juce::Component
{
public:
    LogoLink() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mouseWasClicked() && contains (e.getPosition()))
            juce::URL ("https://loopcult.com").launchInDefaultBrowser();
    }
};

// ---------------------------------------------------------------------------

SektorEditor::SektorEditor (SektorProcessor& p)
    : AudioProcessorEditor (&p), proc (p), look (std::make_unique<SektorLook>())
{
    setLookAndFeel (look.get());
    logo = juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);
    auto& st = proc.apvts;

    auto setupKnob = [this] (juce::Slider& s, juce::Colour colour, bool bipolar, bool text)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        s.setColour (juce::Slider::rotarySliderFillColourId, colour);
        s.getProperties().set ("bipolar", bipolar);
        s.getProperties().set ("text", text);
        s.onValueChange = [this] { repaint(); };
        addAndMakeVisible (s);
    };
    auto signed1 = [] (const char* fmt) { return [fmt] (double v) { return juce::String::formatted (fmt, v); }; };

    for (int b = 0; b < nb; ++b)
    {
        const juce::String id = SektorProcessor::bandId (b);
        meter[b] = std::make_unique<BandMeter> (proc, b);
        addAndMakeVisible (*meter[b]);

        setupKnob (gainKnob[b], bandColour[b], true, true);
        gainAtt[b] = std::make_unique<SliderAtt> (st, "g" + id, gainKnob[b]);
        gainKnob[b].textFromValueFunction = signed1 ("%+.1f");
        setupKnob (widthKnob[b], bandColour[b], true, true);
        widthAtt[b] = std::make_unique<SliderAtt> (st, "w" + id, widthKnob[b]);
        widthKnob[b].textFromValueFunction = signed1 ("%+.0f");

        muteBtn[b].setButtonText ("M"); soloBtn[b].setButtonText ("S");
        phaseBtn[b].setButtonText (juce::String (juce::CharPointer_UTF8 ("\xc3\x98")));
        for (auto* btn : { &muteBtn[b], &soloBtn[b], &phaseBtn[b] })
        {
            btn->setMouseCursor (juce::MouseCursor::PointingHandCursor);
            addAndMakeVisible (*btn);
        }
        muteAtt[b]  = std::make_unique<ButtonAtt> (st, "mu" + id, muteBtn[b]);
        soloAtt[b]  = std::make_unique<ButtonAtt> (st, "so" + id, soloBtn[b]);
        phaseAtt[b] = std::make_unique<ButtonAtt> (st, "ph" + id, phaseBtn[b]);
    }
    static const char* xoIds[4] = { "xo1", "xo2", "xo3", "xo4" };
    for (int i = 0; i < 4; ++i)
    {
        chip[i] = std::make_unique<XoChip> (*st.getParameter (xoIds[i]),
            [this, i] { double f[4]; proc.effectiveCrossovers (f); return (float) f[i]; },
            [this, i] { double f[4]; proc.effectiveCrossovers (f); return i > 0 ? (float) (f[i - 1] * SektorProcessor::xoGap) : 0.0f; },
            [this, i] { double f[4]; proc.effectiveCrossovers (f); return i < 3 ? (float) (f[i + 1] / SektorProcessor::xoGap) : 0.0f; });
        addAndMakeVisible (*chip[i]);
        xoAtt[i] = std::make_unique<juce::ParameterAttachment> (*st.getParameter (xoIds[i]), [this] (float) { repaint(); });
    }

    monitorGrid = std::make_unique<MonitorGrid> (*st.getParameter ("monitor"));
    addAndMakeVisible (*monitorGrid);
    corrView = std::make_unique<CorrView> (proc);
    addAndMakeVisible (*corrView);
    slopeSel = std::make_unique<SegmentedChoice> (*st.getParameter ("slope"), juce::StringArray { "24", "12", "6" });
    addAndMakeVisible (*slopeSel);
    setupKnob (outKnob, juce::Colour (0xfff3f3ef), true, true);
    outAtt = std::make_unique<SliderAtt> (st, "out", outKnob);
    outKnob.textFromValueFunction = signed1 ("%+.1f");

    swapBtn.setButtonText ("LR swap"); monoBtn.setButtonText ("Mono"); dimBtn.setButtonText ("Dim -18");
    bypassBtn.setButtonText ("Bypass");
    for (auto* btn : { &swapBtn, &monoBtn, &dimBtn, &bypassBtn })
    {
        btn->setMouseCursor (juce::MouseCursor::PointingHandCursor);
        addAndMakeVisible (*btn);
    }
    swapAtt = std::make_unique<ButtonAtt> (st, "swap", swapBtn);
    monoAtt = std::make_unique<ButtonAtt> (st, "mono", monoBtn);
    dimBtnAtt = std::make_unique<ButtonAtt> (st, "dim", dimBtn);
    bypassAtt = std::make_unique<ButtonAtt> (st, "bypass", bypassBtn);
    dimAtt = std::make_unique<juce::ParameterAttachment> (*st.getParameter ("dimDb"), [this] (float v) { dimBtn.setButtonText ("Dim " + juce::String (juce::roundToInt (v))); });
    dimAtt->sendInitialUpdate();

    initBtn.setButtonText ("Init");
    initBtn.setClickingTogglesState (false);                    // a plain push button, no state
    initBtn.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    initBtn.onClick = [this] { proc.resetAllToDefaults(); };
    addAndMakeVisible (initBtn);

    logoLink = std::make_unique<LogoLink>();
    addAndMakeVisible (*logoLink);

    const int startW = juce::jlimit (430, 1720, proc.editorWidth.load());
    setResizable (true, false);
    corner = std::make_unique<juce::ResizableCornerComponent> (this, getConstrainer());
    addAndMakeVisible (*corner);
    setResizeLimits (430, 260, 1720, 1040);
    getConstrainer()->setFixedAspectRatio ((double) W / (double) H);
    setSize (startW, juce::roundToInt ((float) startW * (float) H / (float) W));
}

SektorEditor::~SektorEditor()
{
    setLookAndFeel (nullptr);
}

void SektorEditor::refreshForTest()
{
    for (auto& m : meter) m->refresh();
}

void SektorEditor::resized()
{
    if (corner != nullptr)
        corner->setBounds (getWidth() - 12, getHeight() - 12, 12, 12);

    for (int b = 0; b < nb; ++b)
    {
        const int x = colX0 + b * (colW + colGap), cx = x + colW / 2, y = colTop;
        meter[b]->setBounds (x + 10, y + 44, colW - 20, 142);
        gainKnob[b].setBounds (cx - 36, y + 246 - 36, 72, 72);
        widthKnob[b].setBounds (cx - 36, y + 340 - 36, 72, 72);
        const int bw = (colW - 24 - 12) / 3;
        muteBtn[b].setBounds (x + 12, y + 404, bw, 30);
        soloBtn[b].setBounds (x + 12 + bw + 6, y + 404, bw, 30);
        phaseBtn[b].setBounds (x + 12 + 2 * (bw + 6), y + 404, bw, 30);
    }
    for (int i = 0; i < 4; ++i)
        chip[i]->setBounds (colX0 + (i + 1) * (colW + colGap) - colGap / 2 - 23, colTop + 8, 46, 22);

    // the master column
    const int mcx = masterX + colW / 2, my = colTop, mw = colW - 28;
    monitorGrid->setBounds (masterX + 14, my + 44, mw, 66);
    swapBtn.setBounds (masterX + 14, my + 124, mw, 26);
    monoBtn.setBounds (masterX + 14, my + 156, mw, 26);
    corrView->setBounds (masterX + 14, my + 210, mw, 28);
    slopeSel->setBounds (masterX + 14, my + 252, mw, 26);
    outKnob.setBounds (mcx - 32, my + 348 - 32, 64, 64);
    dimBtn.setBounds (masterX + 14, my + 404, mw, 30);
    initBtn.setBounds (masterX, 8, (colW - 6) / 2, 22);                              // header, right end
    bypassBtn.setBounds (masterX + (colW - 6) / 2 + 6, 8, (colW - 6) / 2, 22);
    logoLink->setBounds (8, 3, 38, 32);

    if (getWidth() > 0)
        proc.editorWidth = getWidth();
    const auto scaleT = juce::AffineTransform::scale ((float) getWidth() / (float) W);
    std::vector<juce::Component*> kids { &outKnob, &swapBtn, &monoBtn, &dimBtn, &bypassBtn, &initBtn, slopeSel.get(), logoLink.get(), monitorGrid.get(), corrView.get() };
    for (int b = 0; b < nb; ++b)
        for (auto* c : std::vector<juce::Component*> { meter[b].get(), &gainKnob[b], &widthKnob[b], &muteBtn[b], &soloBtn[b], &phaseBtn[b] }) kids.push_back (c);
    for (auto& c : chip) kids.push_back (c.get());
    for (auto* c : kids) c->setTransform (scaleT);
}

void SektorEditor::paint (juce::Graphics& g)
{
    g.fillAll (cBg);
    g.addTransform (juce::AffineTransform::scale ((float) getWidth() / (float) W));

    g.setColour (cHeader);
    g.fillRect (0, 0, W, 38);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRect (0, 38, W, 2);
    if (logo.isValid())
    {
        g.setColour (juce::Colours::white);
        g.drawImage (logo, juce::Rectangle<float> (12.0f, 9.0f, 28.0f, 20.0f), juce::RectanglePlacement::centred, true);
    }
    g.setColour (cText);
    g.setFont (font (19.0f, true));
    g.drawText ("Sektor", 48, 0, 200, 38, juce::Justification::centredLeft);

    double f[4];
    proc.effectiveCrossovers (f);
    const juce::String dash = juce::String (juce::CharPointer_UTF8 (" \xe2\x80\x93 "));
    const juce::String ranges[nb] = { "20" + dash + fmtHz (f[0]), fmtHz (f[0]) + dash + fmtHz (f[1]), fmtHz (f[1]) + dash + fmtHz (f[2]),
                                      fmtHz (f[2]) + dash + fmtHz (f[3]), fmtHz (f[3]) + dash + "20k" };

    for (int col = 0; col < nb + 1; ++col)
    {
        const bool master = col == nb;
        const int x = colX0 + col * (colW + colGap), cx = x + colW / 2, y = colTop;
        g.setColour (master ? juce::Colour (0xff161616) : cPanel);
        g.fillRoundedRectangle ((float) x, (float) y, (float) colW, (float) colH, 4.0f);
        g.setColour (master ? cAccent.withAlpha (0.5f) : cEdge);
        g.drawRoundedRectangle ((float) x + 0.5f, (float) y + 0.5f, (float) colW - 1.0f, (float) colH - 1.0f, 4.0f, 1.0f);

        g.setColour (cDim);
        g.setFont (font (11.0f));
        if (master)
        {
            g.setColour (cText);
            g.setFont (font (20.0f));
            g.drawText ("master", x, y + 8, colW, 26, juce::Justification::centred);
            g.setColour (cDim);
            g.setFont (font (11.0f));
            g.drawText ("Phase", x, y + 194, colW, 14, juce::Justification::centred);
            g.drawText ("Slope dB/oct", x, y + 282, colW, 14, juce::Justification::centred);
            g.drawText ("Output", x, y + 300, colW, 14, juce::Justification::centred);
        }
        else
        {
            g.setFont (font (12.0f));                                  // quiet and small: the crossover tags are the thing to grab
            g.drawText (ranges[col] + " Hz", x, y + 10, colW, 18, juce::Justification::centred);
            g.setFont (font (11.0f));
            g.drawText ("Gain", x, y + 198, colW, 14, juce::Justification::centred);
            g.drawText ("Width", x, y + 292, colW, 14, juce::Justification::centred);
        }
        juce::ignoreUnused (cx);
    }
}
