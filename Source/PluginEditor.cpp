#include "PluginEditor.h"

namespace
{
    const juce::Colour bgTop    (0xff0a0512);
    const juce::Colour bgBottom (0xff22103d);
    const juce::Colour accentA  (0xffd946ef); // magenta
    const juce::Colour accentB  (0xff8b5cf6); // violeta
    const juce::Colour textDim  (0xffb7a6d6);
    const juce::Colour panelCol (0xff160a28);

    constexpr int kMargin = 16, kGap = 12, kTop = 84, kPanelW = 288, kPanelH = 188, kHeader = 32;

    juce::String formatValue (const char* unit, double v)
    {
        const juce::String u (unit);
        if (u == "%")  return juce::String (juce::roundToInt (v * 100.0)) + "%";
        if (u == "Hz") return v >= 1000.0 ? juce::String (v / 1000.0, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
        if (u == "dB") return juce::String (v, 1) + " dB";
        if (u == "ms") return juce::String (juce::roundToInt (v)) + " ms";
        if (u == "s")  return juce::String (v, 2) + " s";
        if (u == "st") return juce::String (v, 1) + " st";
        if (u == ":1") return juce::String (v, 1) + ":1";
        return juce::String (v, 2);
    }

    double parseValue (const char* unit, const juce::String& text)
    {
        const juce::String u (unit);
        double v = text.getDoubleValue();
        if (u == "%") return v / 100.0;
        if (u == "Hz" && text.containsIgnoreCase ("k")) return v * 1000.0;
        return v;
    }
}

VoxLookAndFeel::VoxLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::TextEditor::highlightColourId, accentB);
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff2a1748));
    setColour (juce::ComboBox::textColourId, juce::Colours::white);
    setColour (juce::ComboBox::outlineColourId, accentB.withAlpha (0.5f));
    setColour (juce::ComboBox::arrowColourId, accentA);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1a0d2e));
    setColour (juce::PopupMenu::textColourId, juce::Colours::white);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accentB);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
}

void VoxLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                       float sliderPos, float startAngle, float endAngle, juce::Slider&)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (4.0f);
    const float r  = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const float cx = bounds.getCentreX();
    const float cy = bounds.getCentreY();
    const float angle = startAngle + sliderPos * (endAngle - startAngle);
    const float arcR = r - 2.0f;

    juce::Path track;
    track.addCentredArc (cx, cy, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colour (0xff2a1748));
    g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path val;
    val.addCentredArc (cx, cy, arcR, arcR, 0.0f, startAngle, angle, true);
    g.setColour (accentA.withAlpha (0.25f));
    g.strokePath (val, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setGradientFill (juce::ColourGradient (accentB, cx - r, cy, accentA, cx + r, cy, false));
    g.strokePath (val, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float br = r * 0.66f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3b2266), cx, cy - br,
                                             juce::Colour (0xff120a22), cx, cy + br, false));
    g.fillEllipse (cx - br, cy - br, br * 2.0f, br * 2.0f);
    g.setColour (juce::Colour (0x40ffffff));
    g.drawEllipse (cx - br, cy - br, br * 2.0f, br * 2.0f, 1.0f);

    juce::Path p;
    p.addRoundedRectangle (-1.8f, -br + 2.0f, 3.6f, br * 0.45f, 1.8f);
    g.setColour (juce::Colours::white);
    g.fillPath (p, juce::AffineTransform::rotation (angle).translated (cx, cy));
}

void VoxLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    const auto area = b.getLocalBounds().toFloat().reduced (3.0f);
    const float d = juce::jmin (area.getWidth(), area.getHeight());
    const auto c = area.withSizeKeepingCentre (d, d);
    const bool on = b.getToggleState();

    if (on)
    {
        g.setColour (accentA.withAlpha (0.35f));
        g.fillEllipse (c.expanded (3.0f));
    }
    g.setColour (on ? accentA : juce::Colour (0xff3a2a55));
    g.fillEllipse (c.reduced (2.0f));
    g.setColour (juce::Colours::white.withAlpha (highlighted ? 0.8f : 0.35f));
    g.drawEllipse (c.reduced (2.0f), 1.2f);
}

VoxDmntEditor::VoxDmntEditor (VoxDmntProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    setSize (kMargin * 2 + kPanelW * 3 + kGap * 2, kTop + kPanelH * 3 + kGap * 2 + kMargin);

    for (int i = 0; i < vp::NUM_PARAMS; ++i)
    {
        const vp::Def& d = vp::defs[i];
        const juce::String id (d.id);

        if (d.kind == vp::Knob)
        {
            auto& s = knobs[i];
            s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 18);
            s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                   juce::MathConstants<float>::pi * 2.75f, true);
            const char* unit = d.unit;
            s.textFromValueFunction = [unit] (double v) { return formatValue (unit, v); };
            s.valueFromTextFunction = [unit] (const juce::String& t) { return parseValue (unit, t); };
            addAndMakeVisible (s);
            sliderAtt[i] = std::make_unique<APVTS::SliderAttachment> (proc.apvts, id, s);
            if (auto* param = proc.apvts.getParameter (id))
                s.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
        }
        else if (d.kind == vp::Toggle)
        {
            addAndMakeVisible (toggles[i]);
            buttonAtt[i] = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, id, toggles[i]);
        }
        else
        {
            combos[i].addItemList (juce::StringArray::fromTokens (d.choices, "|", ""), 1);
            addAndMakeVisible (combos[i]);
            comboAtt[i] = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, id, combos[i]);
        }
    }
}

VoxDmntEditor::~VoxDmntEditor()
{
    setLookAndFeel (nullptr);
}

void VoxDmntEditor::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();

    g.setGradientFill (juce::ColourGradient (bgTop, 0.0f, 0.0f, bgBottom, 0.0f, area.getHeight(), false));
    g.fillAll();
    g.setGradientFill (juce::ColourGradient (accentA.withAlpha (0.16f), area.getCentreX(), area.getHeight(),
                                             juce::Colours::transparentBlack, area.getCentreX(), area.getHeight() * 0.3f, true));
    g.fillAll();

    // gotas de jarabe
    struct Drip { float x, len, w; };
    const Drip drips[] = { { 0.04f, 30, 14 }, { 0.15f, 16, 10 }, { 0.29f, 44, 16 }, { 0.43f, 20, 11 },
                           { 0.58f, 36, 15 }, { 0.72f, 14, 9 },  { 0.85f, 28, 13 }, { 0.96f, 38, 14 } };
    g.setColour (juce::Colour (0xff6d28d9).withAlpha (0.85f));
    g.fillRect (0.0f, 0.0f, area.getWidth(), 12.0f);
    for (auto& d : drips)
    {
        const float x = d.x * area.getWidth();
        g.fillRoundedRectangle (x - d.w * 0.5f, 0.0f, d.w, 12.0f + d.len, d.w * 0.5f);
        g.fillEllipse (x - d.w * 0.7f, 12.0f + d.len - d.w * 0.7f, d.w * 1.4f, d.w * 1.4f);
    }
    g.setColour (juce::Colour (0x40ffffff));
    g.fillRect (0.0f, 0.0f, area.getWidth(), 2.0f);

    g.setColour (juce::Colours::white);
    g.setFont (juce::Font (28.0f, juce::Font::bold));
    g.drawText ("VOX DMNT", kMargin + 4, 46, 300, 32, juce::Justification::centredLeft);
    g.setColour (textDim);
    g.setFont (juce::Font (11.0f));
    g.drawText ("VOCAL CHAIN  -  TUNE > GATE > EQ > COMP > DE-ESS > DRIVE > DBL/DLY > VERB > LIMIT",
                kMargin + 180, 54, 600, 16, juce::Justification::centredLeft);

    // paneles
    for (int m = 0; m < vp::numModules; ++m)
    {
        const auto b = panelBounds[m].toFloat();
        g.setColour (panelCol.withAlpha (0.9f));
        g.fillRoundedRectangle (b, 10.0f);
        g.setColour (accentB.withAlpha (0.35f));
        g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.0f);

        g.setColour (juce::Colours::white);
        g.setFont (juce::Font (13.0f, juce::Font::bold));
        g.drawText (juce::String (m + 1) + "  " + vp::moduleNames[m], panelBounds[m].getX() + 12, panelBounds[m].getY() + 4,
                    200, kHeader - 8, juce::Justification::centredLeft);
    }

    // nombres de perillas
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    g.setColour (textDim);
    for (int i = 0; i < vp::NUM_PARAMS; ++i)
        if (vp::defs[i].kind == vp::Knob)
        {
            const auto kb = knobs[i].getBounds();
            g.drawText (juce::String (vp::defs[i].name).toUpperCase(), kb.getX(), kb.getY() - 2, kb.getWidth(), 14,
                        juce::Justification::centred);
        }
}

void VoxDmntEditor::resized()
{
    for (int m = 0; m < vp::numModules; ++m)
    {
        const int col = m % 3, row = m / 3;
        panelBounds[m] = { kMargin + col * (kPanelW + kGap), kTop + row * (kPanelH + kGap), kPanelW, kPanelH };
    }

    for (int m = 0; m < vp::numModules; ++m)
    {
        const auto pb = panelBounds[m];
        std::vector<int> knobIdx;
        int comboCount = 0;

        for (int i = 0; i < vp::NUM_PARAMS; ++i)
        {
            if (vp::defs[i].module != m) continue;
            if (vp::defs[i].kind == vp::Toggle)
                toggles[i].setBounds (pb.getRight() - 34, pb.getY() + 4, 24, 24);
            else if (vp::defs[i].kind == vp::Knob)
                knobIdx.push_back (i);
            else
                ++comboCount;
        }

        int y = pb.getY() + kHeader;
        if (comboCount > 0)
        {
            const int cw = (pb.getWidth() - 24 - 8 * (comboCount - 1)) / comboCount;
            int cx = pb.getX() + 12;
            for (int i = 0; i < vp::NUM_PARAMS; ++i)
                if (vp::defs[i].module == m && vp::defs[i].kind == vp::Choice)
                {
                    combos[i].setBounds (cx, y, cw, 24);
                    cx += cw + 8;
                }
            y += 30;
        }

        const int nk = (int) knobIdx.size();
        const int kw = (pb.getWidth() - 16) / std::max (1, nk);
        const int kh = pb.getBottom() - 8 - (y + 14);
        for (int k = 0; k < nk; ++k)
            knobs[knobIdx[(size_t) k]].setBounds (pb.getX() + 8 + k * kw, y + 14, kw, kh);
    }
}
